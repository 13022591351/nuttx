/****************************************************************************
 * arch/arm64/src/rk3588/rk3588_pcie.c
 *
 * SPDX-License-Identifier: Apache-2.0
 *
 * Licensed to the Apache Software Foundation (ASF) under one or more
 * contributor license agreements.  See the NOTICE file distributed with
 * this work for additional information regarding copyright ownership.  The
 * ASF licenses this file to you under the Apache License, Version 2.0 (the
 * "License"); you may not use this file except in compliance with the
 * License.  You may obtain a copy of the License at
 *
 *   http://www.apache.org/licenses/LICENSE-2.0
 *
 * Unless required by applicable law or agreed to in writing, software
 * distributed under the License is distributed on an "AS IS" BASIS, WITHOUT
 * WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.  See the
 * License for the specific language governing permissions and limitations
 * under the License.
 *
 ****************************************************************************/

/****************************************************************************
 * Included Files
 ****************************************************************************/

#include <nuttx/config.h>

#ifdef CONFIG_RK3588_PCIE2X1L2

#include <errno.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include <nuttx/arch.h>
#include <nuttx/cache.h>
#include <nuttx/irq.h>
#include <arch/barriers.h>
#include <arch/chip/chip.h>
#include <arch/chip/irq.h>

#include "arm64_arch.h"
#include "rk3588_boot.h"
#include "rk3588_pcie.h"

/****************************************************************************
 * Pre-processor Definitions
 ****************************************************************************/

/* Rockchip APB client wrapper control encodings */

#define RK3588_PCIE_CLIENT_RC_MODE_VAL     0x00f00040u
#define RK3588_PCIE_CLIENT_LTSSM_EN_VAL    0x000c000cu
#define RK3588_PCIE_CLIENT_POWER_NO_CLKREQ 0x30011000u
#define RK3588_PCIE_CLIENT_HOT_RST_ENHANCE 0x00120010u

/* DesignWare DBI bitfields */

#define DWC_DBI_RO_WR_EN                   (1u << 0)
#define DWC_PORT_LOGIC_SPEED_CHANGE        (1u << 17)

/* Standard PCI configuration space constants */

#define PCI_CMD_IO                         (1u << 0)
#define PCI_CMD_MEMORY                     (1u << 1)
#define PCI_CMD_MASTER                     (1u << 2)
#define PCI_CMD_SERR                       (1u << 8)
#define PCI_CMD_INTX_DISABLE               (1u << 10)
#define PCI_STATUS_CAP_LIST                (1u << 4)

#define PCI_CAP_ID_MSI                     0x05u
#define PCI_CAP_ID_EXP                     0x10u
#define PCI_CAP_ID_MSIX                    0x11u

#define PCI_MSI_FLAGS_ENABLE               (1u << 0)
#define PCI_MSIX_FLAGS_ENABLE              (1u << 15)

#define PCI_EXP_LNKCAP_OFF                 0x0cu
#define PCI_EXP_LNKCTL_OFF                 0x10u
#define PCI_EXP_LNKSTA_OFF                 0x12u
#define PCI_EXP_LNKCTL2_OFF                0x30u
#define PCI_EXP_LNKCTL_RL                  (1u << 5)
#define PCI_EXP_LNKSTA_LT                  (1u << 11)

/* DesignWare Unrolled iATU registers (stride 0x200 per region) */

#define DWC_IATU_STRIDE                    0x200ul
#define DWC_IATU_IB_OFFSET                 0x100ul
#define DWC_IATU_CTRL1                     0x00ul
#define DWC_IATU_CTRL2                     0x04ul
#define DWC_IATU_LOWER_BASE                0x08ul
#define DWC_IATU_UPPER_BASE                0x0cul
#define DWC_IATU_LOWER_LIMIT               0x10ul
#define DWC_IATU_LOWER_TARGET              0x14ul
#define DWC_IATU_UPPER_TARGET              0x18ul
#define DWC_IATU_UPPER_LIMIT               0x20ul

#define DWC_IATU_TYPE_MEM                  0x00000000u
#define DWC_IATU_TYPE_CFG0                 0x00000004u
#define DWC_IATU_REGION_EN                 (1u << 31)
#define DWC_IATU_NUM_REGIONS               8u

#define RK3588_PCIE_LINK_WAIT_US           120000u
#define RK3588_PCIE_RETRAIN_WAIT_US        50000u
#define RK3588_PCIE_POLL_STEP_US           100u

/****************************************************************************
 * Private Data
 ****************************************************************************/

static rk3588_pcie_intx_cb_t    g_pcie_intx_cb     = NULL;
static void                    *g_pcie_intx_arg    = NULL;
static rk3588_pcie_quiesce_cb_t g_pcie_quiesce_cb  = NULL;
static void                    *g_pcie_quiesce_arg = NULL;
static bool                     g_pcie_rc_inited   = false;
static uint8_t                  g_pcie_rc_exp_cap  = 0u;

/****************************************************************************
 * Private Functions
 ****************************************************************************/

static inline uintptr_t rk3588_pcie_apb_addr(uint32_t off)
{
  return (uintptr_t)RK3588_PCIE2X1L2_APB_BASE + (uintptr_t)off;
}

static inline uintptr_t rk3588_pcie_dbi_addr(uint32_t off)
{
  return (uintptr_t)RK3588_PCIE2X1L2_DBI_BASE + (uintptr_t)off;
}

static inline uintptr_t rk3588_pcie_dbi2_addr(uint32_t off)
{
  return (uintptr_t)RK3588_PCIE2X1L2_DBI_BASE +
         (uintptr_t)RK3588_PCIE_DBI2_OFFSET + (uintptr_t)off;
}

static inline uintptr_t rk3588_pcie_atu_ob_addr(uint32_t idx, uint32_t reg)
{
  return (uintptr_t)RK3588_PCIE2X1L2_DBI_BASE +
         (uintptr_t)RK3588_PCIE_DBI_IATU_BASE +
         ((uintptr_t)idx * DWC_IATU_STRIDE) + (uintptr_t)reg;
}

static inline uintptr_t rk3588_pcie_atu_ib_addr(uint32_t idx, uint32_t reg)
{
  return (uintptr_t)RK3588_PCIE2X1L2_DBI_BASE +
         (uintptr_t)RK3588_PCIE_DBI_IATU_BASE +
         ((uintptr_t)idx * DWC_IATU_STRIDE) +
         DWC_IATU_IB_OFFSET + (uintptr_t)reg;
}

static inline uintptr_t rk3588_pcie_cfg0_addr(uint32_t off)
{
  return (uintptr_t)RK3588_PCIE_OB1_CFG0_BASE + (uintptr_t)off;
}

static uint8_t rk3588_pcie_find_cap_base(uintptr_t cfg_base,
                                         uint8_t target_id)
{
  uint16_t status;
  uint8_t ptr;
  unsigned int hops;

  status = getreg16(cfg_base + 0x06u);
  if ((status & PCI_STATUS_CAP_LIST) == 0u)
    {
      return 0u;
    }

  ptr = (uint8_t)(getreg8(cfg_base + 0x34u) & 0xfcu);

  for (hops = 0u; (hops < 48u) && (ptr >= 0x40u); hops++)
    {
      const uint16_t hdr = getreg16(cfg_base + ptr);
      const uint8_t id   = (uint8_t)(hdr & 0xffu);
      const uint8_t next = (uint8_t)((hdr >> 8) & 0xfcu);

      if (id == 0xffu)
        {
          break;
        }

      if (id == target_id)
        {
          return ptr;
        }

      if (next == ptr)
        {
          break;
        }

      ptr = next;
    }

  return 0u;
}

static int rk3588_pcie_prog_outbound_atu(uint32_t idx, uint32_t type,
                                         uint64_t cpu_addr,
                                         uint64_t pci_addr, uint64_t size)
{
  const uint64_t limit = cpu_addr + size - 1ULL;
  unsigned int retry;

  putreg32((uint32_t)(cpu_addr & 0xffffffffull),
           rk3588_pcie_atu_ob_addr(idx, DWC_IATU_LOWER_BASE));
  putreg32((uint32_t)(cpu_addr >> 32),
           rk3588_pcie_atu_ob_addr(idx, DWC_IATU_UPPER_BASE));
  putreg32((uint32_t)(limit & 0xffffffffull),
           rk3588_pcie_atu_ob_addr(idx, DWC_IATU_LOWER_LIMIT));
  putreg32((uint32_t)(limit >> 32),
           rk3588_pcie_atu_ob_addr(idx, DWC_IATU_UPPER_LIMIT));
  putreg32((uint32_t)(pci_addr & 0xffffffffull),
           rk3588_pcie_atu_ob_addr(idx, DWC_IATU_LOWER_TARGET));
  putreg32((uint32_t)(pci_addr >> 32),
           rk3588_pcie_atu_ob_addr(idx, DWC_IATU_UPPER_TARGET));
  putreg32(type, rk3588_pcie_atu_ob_addr(idx, DWC_IATU_CTRL1));
  putreg32(DWC_IATU_REGION_EN, rk3588_pcie_atu_ob_addr(idx, DWC_IATU_CTRL2));
  UP_DSB();

  for (retry = 0u; retry < 100u; retry++)
    {
      if ((getreg32(rk3588_pcie_atu_ob_addr(idx, DWC_IATU_CTRL2)) &
           DWC_IATU_REGION_EN) != 0u)
        {
          return OK;
        }

      up_udelay(100);
    }

  return -ETIMEDOUT;
}

static int rk3588_pcie_intx_isr(int irq, void *context, void *arg)
{
  uint32_t status;

  UNUSED(irq);
  UNUSED(context);
  UNUSED(arg);

  /* PCIE_CLIENT_INTR_STATUS_LEGACY (0x08) is a live level-status register
   * (NOT write-1-to-clear). Only bits [3:0] report INTA..INTD level state.
   */

  status = getreg32(rk3588_pcie_apb_addr(
                    RK3588_PCIE_CLIENT_INTR_STATUS_LGC)) & 0x0fu;
  if (status == 0u)
    {
      return OK;
    }

  if (g_pcie_intx_cb == NULL)
    {
      /* Fail-safe against level-triggered INTx storm if unconfigured. */

      rk3588_pcie_intx_mask(0x0fu);
      up_disable_irq(RK3588_IRQ_PCIE2X1L2_LEGACY);
      return OK;
    }

  /* Endpoint callback performs its own valid BAR0 Non-Posted readback and
   * DSB to flush Posted MWr TLPs before returning for GIC EOI.
   */

  g_pcie_intx_cb(status, g_pcie_intx_arg);
  return OK;
}

/****************************************************************************
 * Public Functions
 ****************************************************************************/

bool rk3588_pcie_link_up(void)
{
  const uint32_t ltssm = getreg32(rk3588_pcie_apb_addr(
                                  RK3588_PCIE_CLIENT_LTSSM_STATUS));

  return (ltssm & RK3588_PCIE_LINK_UP_MASK) == RK3588_PCIE_LINK_UP_MASK;
}

uint32_t rk3588_pcie_get_ltssm_status(void)
{
  return getreg32(rk3588_pcie_apb_addr(RK3588_PCIE_CLIENT_LTSSM_STATUS));
}

uint32_t rk3588_pcie_read_rc_id(void)
{
  return getreg32(rk3588_pcie_dbi_addr(RK3588_PCIE_DBI_VENDOR_DEVICE_ID));
}

void rk3588_pcie_intx_mask(uint32_t pin_mask)
{
  uint32_t regval = 0u;
  unsigned int pin;

  pin_mask &= 0x0fu;
  if (pin_mask == 0u)
    {
      return;
    }

  if (pin_mask == 0x0fu)
    {
      regval = RK3588_PCIE_INTR_MASK_ALL;
    }
  else
    {
      for (pin = 0u; pin < 4u; pin++)
        {
          if ((pin_mask & (1u << pin)) != 0u)
            {
              regval |= (0x00110011u << pin);
            }
        }
    }

  putreg32(regval, rk3588_pcie_apb_addr(RK3588_PCIE_CLIENT_INTR_MASK_LGC));
  UP_DSB();
}

void rk3588_pcie_intx_unmask(uint32_t pin_mask)
{
  uint32_t regval = 0u;
  unsigned int pin;

  pin_mask &= 0x0fu;
  if (pin_mask == 0u)
    {
      return;
    }

  if (pin_mask == 0x0fu)
    {
      regval = RK3588_PCIE_INTR_UNMASK_ALL;
    }
  else
    {
      for (pin = 0u; pin < 4u; pin++)
        {
          if ((pin_mask & (1u << pin)) != 0u)
            {
              regval |= (0x00110000u << pin);
            }
        }
    }

  putreg32(regval, rk3588_pcie_apb_addr(RK3588_PCIE_CLIENT_INTR_MASK_LGC));
  UP_DSB();
}

int rk3588_pcie_initialize(void)
{
  uint32_t rc_id;
  uint32_t val;
  uint32_t idx;
  uint32_t elapsed_us;
  uint8_t exp_cap;
  int ret;

  /* Mask all Legacy INTx and disable GIC INTID 282 during RC bring-up. */

  rk3588_pcie_intx_mask(0x0fu);
  up_disable_irq(RK3588_IRQ_PCIE2X1L2_LEGACY);

  /* Verify DesignWare RC DBI responds with Rockchip Vendor ID (0x1d87). */

  rc_id = rk3588_pcie_read_rc_id();
  if ((rc_id & 0xffffu) != RK3588_PCIE_VENDOR_ROCKCHIP)
    {
      return -ENODEV;
    }

  /* Enable DBI read-only register writes. */

  val = getreg32(rk3588_pcie_dbi_addr(RK3588_PCIE_DBI_MISC_CONTROL_1));
  putreg32(val | DWC_DBI_RO_WR_EN,
           rk3588_pcie_dbi_addr(RK3588_PCIE_DBI_MISC_CONTROL_1));
  UP_DSB();

  /* Disable RC BAR0/BAR1 masks via DBI2 and disable all 8 Inbound + 8
   * Outbound iATU regions so Endpoint Bus-Master DMA passes 1:1 to < 4 GB
   * physical DDR (PDMA_NC) without Inbound translation.
   */

  putreg32(0u, rk3588_pcie_dbi2_addr(0x10u));
  putreg32(0u, rk3588_pcie_dbi2_addr(0x14u));

  for (idx = 0u; idx < DWC_IATU_NUM_REGIONS; idx++)
    {
      putreg32(0u, rk3588_pcie_atu_ib_addr(idx, DWC_IATU_CTRL2));
      putreg32(0u, rk3588_pcie_atu_ob_addr(idx, DWC_IATU_CTRL2));
    }

  UP_DSB();

  /* Configure Rockchip APB client wrapper: enable LTSSM enhance, clear
   * APP_DLY2_EN, assert CLKREQ# low for refclk, select RC mode.
   */

  putreg32(RK3588_PCIE_CLIENT_HOT_RST_ENHANCE,
           rk3588_pcie_apb_addr(RK3588_PCIE_CLIENT_HOT_RESET_CTRL));

  if (!rk3588_pcie_link_up())
    {
      putreg32(RK3588_PCIE_CLIENT_POWER_NO_CLKREQ,
               rk3588_pcie_apb_addr(RK3588_PCIE_CLIENT_POWER));
      putreg32(RK3588_PCIE_CLIENT_RC_MODE_VAL,
               rk3588_pcie_apb_addr(RK3588_PCIE_CLIENT_GENERAL_CON));
    }

  /* Configure RC Type-1 PCI-to-PCI bridge header (bus 0 -> bus 1). */

  val = getreg32(rk3588_pcie_dbi_addr(RK3588_PCIE_DBI_CLASS_REV));
  val = (val & 0x0000ffffu) | (0x0604u << 16);
  putreg32(val, rk3588_pcie_dbi_addr(RK3588_PCIE_DBI_CLASS_REV));

  putreg32(0x00010100u, rk3588_pcie_dbi_addr(RK3588_PCIE_DBI_PRIMARY_BUS));
  putreg32(0xf410f400u,
           rk3588_pcie_dbi_addr(RK3588_PCIE_DBI_MEM_BASE_LIMIT));

  val = getreg32(rk3588_pcie_dbi_addr(RK3588_PCIE_DBI_INT_LINE_PIN));
  val = (val & 0xffff0000u) | 0x0100u; /* INTA pin */
  putreg32(val, rk3588_pcie_dbi_addr(RK3588_PCIE_DBI_INT_LINE_PIN));

  /* Target Gen2 (5.0 GT/s) and arm DesignWare speed change. */

  exp_cap = rk3588_pcie_find_cap_base((uintptr_t)RK3588_PCIE2X1L2_DBI_BASE,
                                      PCI_CAP_ID_EXP);
  g_pcie_rc_exp_cap = exp_cap;
  if (exp_cap != 0u)
    {
      uint32_t lnkcap = getreg32(rk3588_pcie_dbi_addr(
                                 exp_cap + PCI_EXP_LNKCAP_OFF));
      uint16_t lnkctl2 = getreg16(rk3588_pcie_dbi_addr(
                                  exp_cap + PCI_EXP_LNKCTL2_OFF));

      lnkcap  = (lnkcap & ~0x0000000fu) | 2u;
      lnkctl2 = (uint16_t)((lnkctl2 & ~0x000fu) | 2u);
      putreg32(lnkcap, rk3588_pcie_dbi_addr(exp_cap + PCI_EXP_LNKCAP_OFF));
      putreg16(lnkctl2, rk3588_pcie_dbi_addr(exp_cap + PCI_EXP_LNKCTL2_OFF));
    }

  val = getreg32(rk3588_pcie_dbi_addr(RK3588_PCIE_DBI_LINK_WIDTH_SPEED));
  putreg32(val | DWC_PORT_LOGIC_SPEED_CHANGE,
           rk3588_pcie_dbi_addr(RK3588_PCIE_DBI_LINK_WIDTH_SPEED));

  /* Enable IO, Memory, Bus Master, and SERR on RC. */

  val = getreg32(rk3588_pcie_dbi_addr(RK3588_PCIE_DBI_COMMAND_STATUS));
  val = (val & 0x0000ffffu) | PCI_CMD_IO | PCI_CMD_MEMORY |
        PCI_CMD_MASTER | PCI_CMD_SERR;
  putreg32(val, rk3588_pcie_dbi_addr(RK3588_PCIE_DBI_COMMAND_STATUS));

  /* Disable DBI read-only register writes. */

  val = getreg32(rk3588_pcie_dbi_addr(RK3588_PCIE_DBI_MISC_CONTROL_1));
  putreg32(val & ~DWC_DBI_RO_WR_EN,
           rk3588_pcie_dbi_addr(RK3588_PCIE_DBI_MISC_CONTROL_1));
  UP_DSB();

  /* Start LTSSM if link is not yet up; bounded wait <= 120 ms so an
   * unpopulated slot gracefully returns -ENOLINK without hanging or SError.
   */

  if (!rk3588_pcie_link_up())
    {
      putreg32(RK3588_PCIE_CLIENT_LTSSM_EN_VAL,
               rk3588_pcie_apb_addr(RK3588_PCIE_CLIENT_GENERAL_CON));
      UP_DSB();

      for (elapsed_us = 0u; elapsed_us < RK3588_PCIE_LINK_WAIT_US;
           elapsed_us += RK3588_PCIE_POLL_STEP_US)
        {
          if (rk3588_pcie_link_up())
            {
              break;
            }

          up_udelay(RK3588_PCIE_POLL_STEP_US);
        }
    }

  if (!rk3588_pcie_link_up())
    {
      g_pcie_rc_inited = false;
      return -ENOLINK;
    }

  /* If trained at Gen1 (2.5 GT/s), issue one bounded Gen2 retrain. */

  if (exp_cap != 0u)
    {
      const uint16_t lnksta = getreg16(rk3588_pcie_dbi_addr(exp_cap +
                                       PCI_EXP_LNKSTA_OFF));

      if ((lnksta & 0x000fu) == 1u)
        {
          uint16_t lnkctl = getreg16(rk3588_pcie_dbi_addr(exp_cap +
                                     PCI_EXP_LNKCTL_OFF));

          putreg16((uint16_t)(lnkctl | PCI_EXP_LNKCTL_RL),
                   rk3588_pcie_dbi_addr(exp_cap + PCI_EXP_LNKCTL_OFF));
          UP_DSB();

          for (elapsed_us = 0u; elapsed_us < RK3588_PCIE_RETRAIN_WAIT_US;
               elapsed_us += RK3588_PCIE_POLL_STEP_US)
            {
              const uint16_t st = getreg16(rk3588_pcie_dbi_addr(exp_cap +
                                           PCI_EXP_LNKSTA_OFF));

              if (((st & PCI_EXP_LNKSTA_LT) == 0u) && rk3588_pcie_link_up())
                {
                  break;
                }

              up_udelay(RK3588_PCIE_POLL_STEP_US);
            }
        }
    }

  if (!rk3588_pcie_link_up())
    {
      g_pcie_rc_inited = false;
      return -ENOLINK;
    }

  /* Program Unrolled Outbound iATU:
   *   OB0 (MEM)  : CPU 0xf4000000..0xf41fffff (2 MiB) -> PCI 0xf4000000
   *   OB1 (CFG0) : CPU 0xf4f00000..0xf4f0ffff (64 KiB) -> BDF 01:00.0
   */

  ret = rk3588_pcie_prog_outbound_atu(0u, DWC_IATU_TYPE_MEM,
                                      RK3588_PCIE_OB0_MEM_BASE,
                                      RK3588_PCIE_OB0_MEM_BASE,
                                      RK3588_PCIE_OB0_MEM_SIZE);
  if (ret != OK)
    {
      return ret;
    }

  ret = rk3588_pcie_prog_outbound_atu(1u, DWC_IATU_TYPE_CFG0,
                                      RK3588_PCIE_OB1_CFG0_BASE,
                                      (1ULL << 24), /* Bus 1, Dev 0, Func 0 */
                                      RK3588_PCIE_OB1_CFG0_SIZE);
  if (ret != OK)
    {
      return ret;
    }

  g_pcie_rc_inited = true;
  return OK;
}

int rk3588_pcie_probe_endpoint(uint16_t expected_vid,
                               uint16_t expected_pid,
                               struct rk3588_pcie_ep_info_s *info)
{
  uint32_t id_reg;
  uint16_t vid;
  uint16_t pid;
  uint16_t cmd;
  uint32_t bar0_orig;
  uint32_t bar0_mask;
  size_t   bar0_size = 0u;
  uint8_t  cap_ptr;
  unsigned int hops;

  if (!g_pcie_rc_inited || !rk3588_pcie_link_up())
    {
      return -ENOLINK;
    }

  id_reg = getreg32(rk3588_pcie_cfg0_addr(0x00u));
  if ((id_reg == 0xffffffffu) || (id_reg == 0x00000000u))
    {
      return -ENODEV;
    }

  vid = (uint16_t)(id_reg & 0xffffu);
  pid = (uint16_t)((id_reg >> 16) & 0xffffu);

  if ((expected_vid != 0u) &&
      ((vid != expected_vid) || (pid != expected_pid)))
    {
      return -ENXIO;
    }

  /* Walk Endpoint PCI capability list and explicitly disable MSI (0x05)
   * and MSI-X (0x11) so the Endpoint delivers Legacy INTx (INTID 282).
   */

  if ((getreg16(rk3588_pcie_cfg0_addr(0x06u)) & PCI_STATUS_CAP_LIST) != 0u)
    {
      cap_ptr = (uint8_t)(getreg8(rk3588_pcie_cfg0_addr(0x34u)) & 0xfcu);

      for (hops = 0u; (hops < 48u) && (cap_ptr >= 0x40u); hops++)
        {
          const uint16_t hdr = getreg16(rk3588_pcie_cfg0_addr(cap_ptr));
          const uint8_t  cid = (uint8_t)(hdr & 0xffu);
          const uint8_t  nxt = (uint8_t)((hdr >> 8) & 0xfcu);

          if (cid == 0xffu)
            {
              break;
            }

          if (cid == PCI_CAP_ID_MSI)
            {
              uint16_t ctrl = getreg16(rk3588_pcie_cfg0_addr(cap_ptr + 2u));

              putreg16((uint16_t)(ctrl & ~PCI_MSI_FLAGS_ENABLE),
                       rk3588_pcie_cfg0_addr(cap_ptr + 2u));
            }
          else if (cid == PCI_CAP_ID_MSIX)
            {
              uint16_t ctrl = getreg16(rk3588_pcie_cfg0_addr(cap_ptr + 2u));

              putreg16((uint16_t)(ctrl & ~PCI_MSIX_FLAGS_ENABLE),
                       rk3588_pcie_cfg0_addr(cap_ptr + 2u));
            }

          if (nxt == cap_ptr)
            {
              break;
            }

          cap_ptr = nxt;
        }
    }

  /* Disable MEM/IO decode while sizing BAR0, then program BAR0=0xf4000000. */

  cmd = getreg16(rk3588_pcie_cfg0_addr(0x04u));
  putreg16((uint16_t)(cmd & ~(PCI_CMD_IO | PCI_CMD_MEMORY)),
           rk3588_pcie_cfg0_addr(0x04u));
  UP_DSB();

  bar0_orig = getreg32(rk3588_pcie_cfg0_addr(0x10u));
  if ((bar0_orig & 0x01u) != 0u)
    {
      putreg16(cmd, rk3588_pcie_cfg0_addr(0x04u));
      UP_DSB();
      return -ENOTSUP;
    }

  putreg32(0xffffffffu, rk3588_pcie_cfg0_addr(0x10u));
  UP_DSB();
  bar0_mask = getreg32(rk3588_pcie_cfg0_addr(0x10u));

  if ((bar0_mask != 0u) && (bar0_mask != 0xffffffffu))
    {
      const uint32_t addr_mask = bar0_mask & ~0x0fu;

      if (addr_mask != 0u)
        {
          bar0_size = (size_t)((~addr_mask) + 1u);
        }
    }

  if ((bar0_size == 0u) || (bar0_size > (size_t)RK3588_PCIE_OB0_MEM_SIZE))
    {
      putreg32(bar0_orig, rk3588_pcie_cfg0_addr(0x10u));
      putreg16(cmd, rk3588_pcie_cfg0_addr(0x04u));
      UP_DSB();
      return -ENOMEM;
    }

  putreg32((uint32_t)RK3588_PCIE_OB0_MEM_BASE, rk3588_pcie_cfg0_addr(0x10u));
  if ((bar0_orig & 0x06u) == 0x04u)
    {
      /* 64-bit BAR0: clear upper 32 bits in BAR1 */

      putreg32(0u, rk3588_pcie_cfg0_addr(0x14u));
    }

  UP_DSB();

  /* Enable Memory Space + Bus Master and ensure INTX_DISABLE (bit 10) = 0. */

  cmd = (uint16_t)((cmd & ~PCI_CMD_INTX_DISABLE) |
                   PCI_CMD_MEMORY | PCI_CMD_MASTER);
  putreg16(cmd, rk3588_pcie_cfg0_addr(0x04u));
  (void)getreg16(rk3588_pcie_cfg0_addr(0x04u));
  UP_DSB();

  if (info != NULL)
    {
      memset(info, 0, sizeof(*info));
      info->vendor_id     = vid;
      info->device_id     = pid;
      info->revision      = getreg8(rk3588_pcie_cfg0_addr(0x08u));
      info->int_pin       = getreg8(rk3588_pcie_cfg0_addr(0x3du));
      info->bar0_cpu_addr = (uintptr_t)RK3588_PCIE_OB0_MEM_BASE;
      info->bar0_pci_addr = (uint32_t)RK3588_PCIE_OB0_MEM_BASE;
      info->bar0_size     = bar0_size;

      if (g_pcie_rc_exp_cap != 0u)
        {
          const uint16_t lnksta = getreg16(rk3588_pcie_dbi_addr(
                                           g_pcie_rc_exp_cap +
                                           PCI_EXP_LNKSTA_OFF));

          info->link_gen   = (uint8_t)(lnksta & 0x000fu);
          info->link_width = (uint8_t)((lnksta >> 4) & 0x003fu);
        }
    }

  return OK;
}

uintptr_t rk3588_pcie_dbi_base(void)
{
  return (uintptr_t)RK3588_PCIE2X1L2_DBI_BASE;
}

uintptr_t rk3588_pcie_bar_base(void)
{
  return (uintptr_t)RK3588_PCIE_OB0_MEM_BASE;
}

bool rk3588_pcie_dma_addr_valid(uintptr_t paddr, size_t len)
{
#ifdef CONFIG_RK3588_JAILHOUSE_INMATE
  const uintptr_t ddr_start  = g_rk3588_amp_memmap.ddr_base;
  const uintptr_t ddr_end    = g_rk3588_amp_memmap.ddr_end;
  const uintptr_t pdma_start = g_rk3588_amp_memmap.pdma_nc_base;
  const uintptr_t pdma_end   = g_rk3588_amp_memmap.pdma_nc_base +
                               g_rk3588_amp_memmap.pdma_nc_size;
#else
  const uintptr_t ddr_start  = CONFIG_RAMBANK1_ADDR;
  const uintptr_t ddr_end    = CONFIG_RAMBANK1_ADDR + CONFIG_RAMBANK1_SIZE;
  const uintptr_t pdma_start = 0u;
  const uintptr_t pdma_end   = 0u;
#endif
  const uintptr_t align_mask = RK3588_PCIE_DMA_ALIGN - 1u;

  if (len == 0u)
    {
      return false;
    }

  if (((paddr & align_mask) != 0u) || ((len & align_mask) != 0u))
    {
      return false;
    }

  if (((uint64_t)paddr + (uint64_t)len) > 0x100000000ull)
    {
      return false;
    }

  if ((paddr >= ddr_start) && (paddr < ddr_end) &&
      ((ddr_end - paddr) >= len))
    {
      return true;
    }

  if ((pdma_end > pdma_start) && (paddr >= pdma_start) &&
      (paddr < pdma_end) && ((pdma_end - paddr) >= len))
    {
      return true;
    }

  return false;
}

int rk3588_pcie_dma_prepare_rx(uintptr_t addr, size_t len)
{
  if (!rk3588_pcie_dma_addr_valid(addr, len))
    {
      return -EINVAL;
    }

  up_invalidate_dcache(addr, addr + len);
  UP_DSB();
  return OK;
}

int rk3588_pcie_dma_complete_rx(uintptr_t addr, size_t len)
{
  if (!rk3588_pcie_dma_addr_valid(addr, len))
    {
      return -EINVAL;
    }

  up_invalidate_dcache(addr, addr + len);
  UP_DSB();
  return OK;
}

int rk3588_pcie_dma_prepare_tx(uintptr_t addr, size_t len)
{
  if (!rk3588_pcie_dma_addr_valid(addr, len))
    {
      return -EINVAL;
    }

  up_clean_dcache(addr, addr + len);
  UP_DSB();
  return OK;
}

int rk3588_pcie_intx_init(rk3588_pcie_intx_cb_t cb, void *arg)
{
  /* Mask Legacy INTx first so no level-triggered IRQ fires before link and
   * callback readiness are verified.
   */

  up_disable_irq(RK3588_IRQ_PCIE2X1L2_LEGACY);
  rk3588_pcie_intx_mask(0x0fu);

  if (!rk3588_pcie_link_up())
    {
      return -ENOLINK;
    }

  if (cb == NULL)
    {
      return -EINVAL;
    }

  g_pcie_intx_cb  = cb;
  g_pcie_intx_arg = arg;

  /* Attach Legacy INTx (INTID 282 = GIC_SPI 250), bypassing shared ITS. */

  irq_attach(RK3588_IRQ_PCIE2X1L2_LEGACY, rk3588_pcie_intx_isr, NULL);
  up_set_irq_type(RK3588_IRQ_PCIE2X1L2_LEGACY, IRQ_HIGH_LEVEL);

  /* Unmask INTA..INTD in Rockchip pcie2x1l2 client wrapper (hiword-mask). */

  rk3588_pcie_intx_unmask(0x0fu);
  up_enable_irq(RK3588_IRQ_PCIE2X1L2_LEGACY);

  return OK;
}

void rk3588_pcie_intx_unregister(void)
{
  up_disable_irq(RK3588_IRQ_PCIE2X1L2_LEGACY);
  rk3588_pcie_intx_mask(0x0fu);
  irq_detach(RK3588_IRQ_PCIE2X1L2_LEGACY);
  g_pcie_intx_cb  = NULL;
  g_pcie_intx_arg = NULL;
}

int rk3588_pcie_register_quiesce_cb(rk3588_pcie_quiesce_cb_t cb, void *arg)
{
  g_pcie_quiesce_cb  = cb;
  g_pcie_quiesce_arg = arg;
  return OK;
}

void rk3588_pcie_quiesce(void)
{
  rk3588_pcie_intx_mask(0x0fu);
  up_disable_irq(RK3588_IRQ_PCIE2X1L2_LEGACY);

  if (g_pcie_quiesce_cb != NULL)
    {
      g_pcie_quiesce_cb(g_pcie_quiesce_arg);
    }

  /* Clear Endpoint Bus Master Enable so no inbound DMA TLP can be issued
   * across warm inmate reload.
   */

  if (g_pcie_rc_inited && rk3588_pcie_link_up())
    {
      uint16_t cmd = getreg16(rk3588_pcie_cfg0_addr(0x04u));

      if (cmd != 0xffffu)
        {
          putreg16((uint16_t)(cmd & ~PCI_CMD_MASTER),
                   rk3588_pcie_cfg0_addr(0x04u));
          (void)getreg16(rk3588_pcie_cfg0_addr(0x04u));
          UP_DSB();
        }
    }
}

#endif /* CONFIG_RK3588_PCIE2X1L2 */
