/****************************************************************************
 * arch/arm64/src/rk3588/rk3588_pcie.h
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

#ifndef __ARCH_ARM64_SRC_RK3588_RK3588_PCIE_H
#define __ARCH_ARM64_SRC_RK3588_RK3588_PCIE_H

/****************************************************************************
 * Included Files
 ****************************************************************************/

#include <nuttx/config.h>

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <arch/chip/chip.h>

#include "hardware/rk3588_memorymap.h"

#ifdef CONFIG_RK3588_PCIE2X1L2

/****************************************************************************
 * Pre-processor Definitions
 ****************************************************************************/

/* Generic RK3588 DesignWare PCIe 2.0 x1 Lane2 (pcie2x1l2) Root Complex:
 *   - APB wrapper : 0xfe190000 (64 KB)
 *   - Combo PHY0  : 0xfee00000 (64 KB)
 *   - DBI / iATU  : 0xa41000000ull (4 MB, 36-bit physical address)
 *   - Outbound OB0: 0xf4000000 .. 0xf41fffff (2 MiB MEM BAR window)
 *   - Outbound OB1: 0xf4f00000 .. 0xf4f0ffff (64 KiB CFG0 -> BDF 01:00.0)
 *   - Interrupt   : Legacy INTx INTID 282 (GIC_SPI 250, bypasses ITS)
 */

#define RK3588_PCIE_CLIENT_GENERAL_CON     0x0000u
#define RK3588_PCIE_CLIENT_INTR_STATUS_LGC 0x0008u
#define RK3588_PCIE_CLIENT_INTR_MASK_LGC   0x001cu
#define RK3588_PCIE_CLIENT_POWER           0x002cu
#define RK3588_PCIE_CLIENT_HOT_RESET_CTRL  0x0180u
#define RK3588_PCIE_CLIENT_LTSSM_STATUS    0x0300u

/* Rockchip PCIE_CLIENT_INTR_MASK_LEGACY hiword-write encodings:
 * Each INTx pin x in [0..3] uses bit x (INTx_RAW) and bit (x+4) (INTx_SYS),
 * with hiword write-enable bits in [23:16]:
 *   mask   pin x = 0x00110011u << x
 *   unmask pin x = 0x00110000u << x
 */

#define RK3588_PCIE_INTR_MASK_ALL          0x00ff00ffu
#define RK3588_PCIE_INTR_UNMASK_ALL        0x00ff0000u
#define RK3588_PCIE_DMA_ALIGN              64u

#define RK3588_PCIE_LTSSM_SMLH_UP          (1u << 16)
#define RK3588_PCIE_LTSSM_RDLH_UP          (1u << 17)
#define RK3588_PCIE_LINK_UP_MASK           (RK3588_PCIE_LTSSM_SMLH_UP | \
                                            RK3588_PCIE_LTSSM_RDLH_UP)

/* DesignWare DBI, DBI2, and Unrolled iATU offsets */

#define RK3588_PCIE_DBI_VENDOR_DEVICE_ID   0x0000u
#define RK3588_PCIE_DBI_COMMAND_STATUS     0x0004u
#define RK3588_PCIE_DBI_CLASS_REV          0x0008u
#define RK3588_PCIE_DBI_PRIMARY_BUS        0x0018u
#define RK3588_PCIE_DBI_MEM_BASE_LIMIT     0x0020u
#define RK3588_PCIE_DBI_CAP_PTR            0x0034u
#define RK3588_PCIE_DBI_INT_LINE_PIN       0x003cu
#define RK3588_PCIE_DBI_LINK_WIDTH_SPEED   0x080cu
#define RK3588_PCIE_DBI_MISC_CONTROL_1     0x08bcu
#define RK3588_PCIE_DBI2_OFFSET            0x100000ul
#define RK3588_PCIE_DBI_IATU_BASE          0x300000ul

#define RK3588_PCIE_OB0_MEM_BASE           0xf4000000ul
#define RK3588_PCIE_OB0_MEM_SIZE           0x00200000ul
#define RK3588_PCIE_OB1_CFG0_BASE          0xf4f00000ul
#define RK3588_PCIE_OB1_CFG0_SIZE          0x00010000ul

#define RK3588_PCIE_VENDOR_ROCKCHIP        0x1d87u

/****************************************************************************
 * Public Types
 ****************************************************************************/

struct rk3588_pcie_ep_info_s
{
  uint16_t  vendor_id;
  uint16_t  device_id;
  uint8_t   revision;
  uint8_t   link_gen;
  uint8_t   link_width;
  uint8_t   int_pin;
  uintptr_t bar0_cpu_addr;
  uint32_t  bar0_pci_addr;
  size_t    bar0_size;
};

typedef void (*rk3588_pcie_intx_cb_t)(uint32_t intx_status, void *arg);
typedef void (*rk3588_pcie_quiesce_cb_t)(void *arg);

/****************************************************************************
 * Public Function Prototypes
 ****************************************************************************/

#undef EXTERN
#if defined(__cplusplus)
#define EXTERN extern "C"
extern "C"
{
#else
#define EXTERN extern
#endif

int       rk3588_pcie_initialize(void);
int       rk3588_pcie_probe_endpoint(uint16_t expected_vid,
                                     uint16_t expected_pid,
                                     struct rk3588_pcie_ep_info_s *info);
bool      rk3588_pcie_link_up(void);
uint32_t  rk3588_pcie_get_ltssm_status(void);
uint32_t  rk3588_pcie_read_rc_id(void);
void      rk3588_pcie_intx_mask(uint32_t pin_mask);
void      rk3588_pcie_intx_unmask(uint32_t pin_mask);
int       rk3588_pcie_intx_init(rk3588_pcie_intx_cb_t cb, void *arg);
void      rk3588_pcie_intx_unregister(void);
int       rk3588_pcie_register_quiesce_cb(rk3588_pcie_quiesce_cb_t cb,
                                          void *arg);
void      rk3588_pcie_quiesce(void);
uintptr_t rk3588_pcie_dbi_base(void);
uintptr_t rk3588_pcie_bar_base(void);
bool      rk3588_pcie_dma_addr_valid(uintptr_t paddr, size_t len);
int       rk3588_pcie_dma_prepare_rx(uintptr_t addr, size_t len);
int       rk3588_pcie_dma_complete_rx(uintptr_t addr, size_t len);
int       rk3588_pcie_dma_prepare_tx(uintptr_t addr, size_t len);

#undef EXTERN
#if defined(__cplusplus)
}
#endif

#endif /* CONFIG_RK3588_PCIE2X1L2 */
#endif /* __ARCH_ARM64_SRC_RK3588_RK3588_PCIE_H */
