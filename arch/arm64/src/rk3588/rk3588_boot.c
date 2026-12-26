/****************************************************************************
 * arch/arm64/src/rk3588/rk3588_boot.c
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

#include <stdint.h>
#include <nuttx/cache.h>
#include <nuttx/compiler.h>
#include <arch/barriers.h>
#include <arch/chip/chip.h>

#ifdef CONFIG_SMP
#  include "arm64_smp.h"
#endif

#include "arm64_arch.h"
#include "arm64_internal.h"
#include "arm64_mmu.h"
#include "hardware/rk3588_memorymap.h"
#include "rk3588_boot.h"
#include "rk3588_serial.h"

/****************************************************************************
 * Public & Private Data
 ****************************************************************************/

#ifdef CONFIG_RK3588_JAILHOUSE_INMATE

/* Linker-script-defined memory map symbols. All memory base addresses and
 * lengths are resolved via 64-bit R_AARCH64_ABS64 relocations inside
 * g_rk3588_amp_memmap and g_mmu_regions[] (never via small-model ADRP).
 */

extern uint8_t _sddr[];
extern uint8_t _eddr[];
extern uint8_t _szddr[];

extern uint8_t _spdma_nc[];
extern uint8_t _epdma_nc[];
extern uint8_t _szpdma_nc[];

extern uint8_t _ssram_base[];
extern uint8_t _szsram_total[];
extern uint8_t _ssram_text[];
extern uint8_t _esram_text[];
extern uint8_t _szsram_text[];
extern uint8_t _ssram_text_load[];

extern uint8_t _ssram_rw[];
extern uint8_t _szsram_rw[];

extern uint8_t _ssram_data[];
extern uint8_t _esram_data[];
extern uint8_t _ssram_data_load[];

extern uint8_t _ssram_bss[];
extern uint8_t _esram_bss[];
extern uint8_t _esram_heap[];

extern uint8_t _ssram_shmem[];
extern uint8_t _szsram_shmem[];

extern uint8_t _sshmem_linux[];
extern uint8_t _szshmem_linux[];

extern uint8_t _sshmem_peer[];
extern uint8_t _szshmem_peer[];

/* Exported .rodata memory map descriptor populated from linker symbols */

const struct rk3588_amp_memmap_s g_rk3588_amp_memmap =
{
  .ddr_base         = (uintptr_t)_sddr,
  .ddr_end          = (uintptr_t)_eddr,
  .ddr_size         = (size_t)_szddr,
  .pdma_nc_base     = (uintptr_t)_spdma_nc,
  .pdma_nc_size     = (size_t)_szpdma_nc,
  .sram_base        = (uintptr_t)_ssram_base,
  .sram_size        = (size_t)_szsram_total,
  .sram_shmem_base  = (uintptr_t)_ssram_shmem,
  .sram_shmem_size  = (size_t)_szsram_shmem,
  .shmem_linux_base = (uintptr_t)_sshmem_linux,
  .shmem_linux_size = (size_t)_szshmem_linux,
  .shmem_peer_base  = (uintptr_t)_sshmem_peer,
  .shmem_peer_size  = (size_t)_szshmem_peer,
};

/* Exact Stage-1 MMU Table for RK3588 Jailhouse EL1h AMP Inmate:
 *   - All RAM/SRAM/Shmem regions are driven 100% by the board linker script.
 *   - Regions with linker size == 0 (e.g. SHMEM_PEER in single-core scripts)
 *     are skipped by setup_page_tables() and remain Invalid (Unmapped).
 *   - All unauthorized addresses stay Unmapped to prevent Cortex-A76/A55
 *     speculative prefetch Stage-2 faults.
 */

static const struct arm_mmu_region g_mmu_regions[] =
{
  /* Own Private DDR (2 MB L2 blocks; W^X sub-split by g_mmu_nxrt_regions) */

  MMU_REGION_FLAT_ENTRY("AMP_DDR",
                        (uint64_t)_sddr, (uint64_t)_szddr,
                        MT_NORMAL | MT_RW | MT_EXECUTE_NEVER | MT_NS),

  /* Dedicated 2 MiB Non-Cacheable DMA Coherent Pool (MT_NORMAL_NC) */

  MMU_REGION_FLAT_ENTRY("PDMA_NC",
                        (uint64_t)_spdma_nc, (uint64_t)_szpdma_nc,
                        MT_NORMAL_NC | MT_RW | MT_EXECUTE_NEVER | MT_NS),

  /* Inter-core Shared Memory A: Linux <-> this AMP core (2 MB L2 blocks) */

  MMU_REGION_FLAT_ENTRY("SHMEM_LINUX",
                        (uint64_t)_sshmem_linux, (uint64_t)_szshmem_linux,
                        MT_NORMAL_NC | MT_RW | MT_EXECUTE_NEVER | MT_NS),

  /* Optional Inter-core Shared Memory B: Peer RTOS <-> RTOS (size=0 skips) */

  MMU_REGION_FLAT_ENTRY("SHMEM_PEER",
                        (uint64_t)_sshmem_peer, (uint64_t)_szshmem_peer,
                        MT_NORMAL_NC | MT_RW | MT_EXECUTE_NEVER | MT_NS),

  /* Own Private On-Chip System SRAM (.sram.text RO+X, .sram.rw RW+XN) */

  MMU_REGION_FLAT_ENTRY("SYSSRAM_TEXT",
                        (uint64_t)_ssram_text, (uint64_t)_szsram_text,
                        MT_CODE | MT_NS),

  MMU_REGION_FLAT_ENTRY("SYSSRAM_RW",
                        (uint64_t)_ssram_rw, (uint64_t)_szsram_rw,
                        MT_NORMAL | MT_RW | MT_EXECUTE_NEVER | MT_NS),

  /* Shared On-Chip System SRAM (MT_NORMAL_NC, Linux <-> AMP doorbell) */

  MMU_REGION_FLAT_ENTRY("SYSSRAM_SHMEM",
                        (uint64_t)_ssram_shmem, (uint64_t)_szsram_shmem,
                        MT_NORMAL_NC | MT_RW | MT_EXECUTE_NEVER | MT_NS),

  /* GIC-600 Distributor (64 KB = 16 x 4KB L3 pages, Jailhouse trapped) */

  MMU_REGION_FLAT_ENTRY("GICD",
                        CONFIG_GICD_BASE, CONFIG_GICD_SIZE,
                        MT_DEVICE_NGNRNE | MT_RW | MT_EXECUTE_NEVER | MT_NS),

  /* Own GIC-600 Redistributor ONLY (128 KB = 32 x 4KB L3 pages) */

  MMU_REGION_FLAT_ENTRY("GICR_SELF",
                        RK3588_GICR_SELF_BASE, RK3588_GICR_SELF_SIZE,
                        MT_DEVICE_NGNRNE | MT_RW | MT_EXECUTE_NEVER | MT_NS),

  /* Enabled Dedicated DW-APB UART Controllers (4 KB = 1 x 4KB L3 page) */

#ifdef CONFIG_RK3588_UART0
  MMU_REGION_FLAT_ENTRY("UART0",
                        RK3588_UART0_BASE, RK3588_UART_MMU_SIZE,
                        MT_DEVICE_NGNRNE | MT_RW | MT_EXECUTE_NEVER | MT_NS),
#endif
#ifdef CONFIG_RK3588_UART1
  MMU_REGION_FLAT_ENTRY("UART1",
                        RK3588_UART1_BASE, RK3588_UART_MMU_SIZE,
                        MT_DEVICE_NGNRNE | MT_RW | MT_EXECUTE_NEVER | MT_NS),
#endif
#ifdef CONFIG_RK3588_UART2
  MMU_REGION_FLAT_ENTRY("UART2",
                        RK3588_UART2_BASE, RK3588_UART_MMU_SIZE,
                        MT_DEVICE_NGNRNE | MT_RW | MT_EXECUTE_NEVER | MT_NS),
#endif
#ifdef CONFIG_RK3588_UART3
  MMU_REGION_FLAT_ENTRY("UART3",
                        RK3588_UART3_BASE, RK3588_UART_MMU_SIZE,
                        MT_DEVICE_NGNRNE | MT_RW | MT_EXECUTE_NEVER | MT_NS),
#endif
#ifdef CONFIG_RK3588_UART4
  MMU_REGION_FLAT_ENTRY("UART4",
                        RK3588_UART4_BASE, RK3588_UART_MMU_SIZE,
                        MT_DEVICE_NGNRNE | MT_RW | MT_EXECUTE_NEVER | MT_NS),
#endif
#ifdef CONFIG_RK3588_UART5
  MMU_REGION_FLAT_ENTRY("UART5",
                        RK3588_UART5_BASE, RK3588_UART_MMU_SIZE,
                        MT_DEVICE_NGNRNE | MT_RW | MT_EXECUTE_NEVER | MT_NS),
#endif
#ifdef CONFIG_RK3588_UART6
  MMU_REGION_FLAT_ENTRY("UART6",
                        RK3588_UART6_BASE, RK3588_UART_MMU_SIZE,
                        MT_DEVICE_NGNRNE | MT_RW | MT_EXECUTE_NEVER | MT_NS),
#endif
#ifdef CONFIG_RK3588_UART7
  MMU_REGION_FLAT_ENTRY("UART7",
                        RK3588_UART7_BASE, RK3588_UART_MMU_SIZE,
                        MT_DEVICE_NGNRNE | MT_RW | MT_EXECUTE_NEVER | MT_NS),
#endif
#ifdef CONFIG_RK3588_UART8
  MMU_REGION_FLAT_ENTRY("UART8",
                        RK3588_UART8_BASE, RK3588_UART_MMU_SIZE,
                        MT_DEVICE_NGNRNE | MT_RW | MT_EXECUTE_NEVER | MT_NS),
#endif
#ifdef CONFIG_RK3588_UART9
  MMU_REGION_FLAT_ENTRY("UART9",
                        RK3588_UART9_BASE, RK3588_UART_MMU_SIZE,
                        MT_DEVICE_NGNRNE | MT_RW | MT_EXECUTE_NEVER | MT_NS),
#endif
#if !defined(CONFIG_RK3588_UART) && defined(CONFIG_16550_UART0)
  MMU_REGION_FLAT_ENTRY("CONSOLE_UART",
                        CONFIG_16550_UART0_BASE, RK3588_UART_MMU_SIZE,
                        MT_DEVICE_NGNRNE | MT_RW | MT_EXECUTE_NEVER | MT_NS),
#endif

  /* Rockchip Hardware Mailboxes (MAILBOX0 RX / Peer + MAILBOX2 TX).
   * NEVER map mailbox1 (0xfec70000) -- its clock is gated on hardware.
   */

  MMU_REGION_FLAT_ENTRY("MAILBOX0",
                        RK3588_MAILBOX0_BASE, RK3588_MAILBOX_MMU_SIZE,
                        MT_DEVICE_NGNRNE | MT_RW | MT_EXECUTE_NEVER | MT_NS),

  MMU_REGION_FLAT_ENTRY("MAILBOX2",
                        RK3588_MAILBOX2_BASE, RK3588_MAILBOX_MMU_SIZE,
                        MT_DEVICE_NGNRNE | MT_RW | MT_EXECUTE_NEVER | MT_NS),

  /* Enabled Dedicated SPI Controllers (4 KB = 1 x 4KB L3 page each) */

#ifdef CONFIG_RK3588_SPI0
  MMU_REGION_FLAT_ENTRY("SPI0",
                        RK3588_SPI0_BASE, RK3588_SPI_MMU_SIZE,
                        MT_DEVICE_NGNRNE | MT_RW | MT_EXECUTE_NEVER | MT_NS),
#endif
#ifdef CONFIG_RK3588_SPI1
  MMU_REGION_FLAT_ENTRY("SPI1",
                        RK3588_SPI1_BASE, RK3588_SPI_MMU_SIZE,
                        MT_DEVICE_NGNRNE | MT_RW | MT_EXECUTE_NEVER | MT_NS),
#endif
#ifdef CONFIG_RK3588_SPI2
  MMU_REGION_FLAT_ENTRY("SPI2",
                        RK3588_SPI2_BASE, RK3588_SPI_MMU_SIZE,
                        MT_DEVICE_NGNRNE | MT_RW | MT_EXECUTE_NEVER | MT_NS),
#endif
#ifdef CONFIG_RK3588_SPI3
  MMU_REGION_FLAT_ENTRY("SPI3",
                        RK3588_SPI3_BASE, RK3588_SPI_MMU_SIZE,
                        MT_DEVICE_NGNRNE | MT_RW | MT_EXECUTE_NEVER | MT_NS),
#endif
#ifdef CONFIG_RK3588_SPI4
  MMU_REGION_FLAT_ENTRY("SPI4",
                        RK3588_SPI4_BASE, RK3588_SPI_MMU_SIZE,
                        MT_DEVICE_NGNRNE | MT_RW | MT_EXECUTE_NEVER | MT_NS),
#endif

#ifdef CONFIG_RK3588_PCIE2X1L2
  /* RK3588 PCIe 2.0 x1 Lane2 Root Complex & Combo PHY0 MMIO windows */

  MMU_REGION_FLAT_ENTRY("COMBPHY0_PS",
                        RK3588_COMBPHY0_PS_BASE, RK3588_COMBPHY0_PS_SIZE,
                        MT_DEVICE_NGNRNE | MT_RW | MT_EXECUTE_NEVER | MT_NS),

  MMU_REGION_FLAT_ENTRY("PCIE2X1L2_APB",
                        RK3588_PCIE2X1L2_APB_BASE, RK3588_PCIE2X1L2_APB_SIZE,
                        MT_DEVICE_NGNRNE | MT_RW | MT_EXECUTE_NEVER | MT_NS),

  MMU_REGION_FLAT_ENTRY("PCIE2X1L2_DBI",
                        RK3588_PCIE2X1L2_DBI_BASE, RK3588_PCIE2X1L2_DBI_SIZE,
                        MT_DEVICE_NGNRNE | MT_RW | MT_EXECUTE_NEVER | MT_NS),

  MMU_REGION_FLAT_ENTRY("PCIE2X1L2_BAR",
                        RK3588_PCIE2X1L2_BAR_BASE, RK3588_PCIE2X1L2_BAR_SIZE,
                        MT_DEVICE_NGNRNE | MT_RW | MT_EXECUTE_NEVER | MT_NS),
#endif /* CONFIG_RK3588_PCIE2X1L2 */
};

#else /* !CONFIG_RK3588_JAILHOUSE_INMATE */

static const struct arm_mmu_region g_mmu_regions[] =
{
#if RK3588_CONSOLE_UART_BASE != 0
  MMU_REGION_FLAT_ENTRY("CONSOLE_UART",
                        RK3588_CONSOLE_UART_BASE, RK3588_UART_MMU_SIZE,
                        MT_DEVICE_NGNRNE | MT_RW | MT_SECURE),
#endif

  MMU_REGION_FLAT_ENTRY("GICD",
                        CONFIG_GICD_BASE, CONFIG_GICD_SIZE,
                        MT_DEVICE_NGNRNE | MT_RW | MT_SECURE),

  MMU_REGION_FLAT_ENTRY("GICR",
                        CONFIG_GICR_BASE, CONFIG_GICR_SIZE,
                        MT_DEVICE_NGNRNE | MT_RW | MT_SECURE),

  MMU_REGION_FLAT_ENTRY("DRAM0_S0",
                        CONFIG_RAMBANK1_ADDR, CONFIG_RAMBANK1_SIZE,
                        MT_NORMAL | MT_RW | MT_SECURE),
};

#endif /* CONFIG_RK3588_JAILHOUSE_INMATE */

const struct arm_mmu_config g_mmu_config =
{
  .num_regions = nitems(g_mmu_regions),
  .mmu_regions = g_mmu_regions,
};

/****************************************************************************
 * Private Functions
 ****************************************************************************/

#ifdef CONFIG_RK3588_JAILHOUSE_INMATE
static void rk3588_sram_early_init(void)
{
  /* Runs before Stage-1 MMU enable (SCTLR_EL1.M == 0): use strictly 8-byte
   * aligned word accesses so Device-nGnRnE alignment rules are satisfied.
   */

  volatile uint64_t *dst;
  const volatile uint64_t *src;
  volatile uint64_t *end;

  /* Flush & invalidate private System SRAM [_ssram_text, _esram_heap)
   * through DynamIQ shared L3 to PoC BEFORE writing physical SRAM with
   * SCTLR_EL1.M == 0, preventing stale L3 lines from shadowing SRAM after
   * MMU + D-Cache enable on warm reload.
   */

  up_flush_dcache((uintptr_t)_ssram_text, (uintptr_t)_esram_heap);

  /* Copy .sram.text from DDR LMA into private System SRAM */

  src = (const volatile uint64_t *)_ssram_text_load;
  dst = (volatile uint64_t *)_ssram_text;
  end = (volatile uint64_t *)_esram_text;
  while (dst < end)
    {
      *dst++ = *src++;
    }

  /* Copy .sram.data from DDR LMA into private System SRAM */

  src = (const volatile uint64_t *)_ssram_data_load;
  dst = (volatile uint64_t *)_ssram_data;
  end = (volatile uint64_t *)_esram_data;
  while (dst < end)
    {
      *dst++ = *src++;
    }

  /* Zero .sram.bss in private System SRAM */

  dst = (volatile uint64_t *)_ssram_bss;
  end = (volatile uint64_t *)_esram_bss;
  while (dst < end)
    {
      *dst++ = 0ULL;
    }

  /* Synchronize SRAM writes and invalidate I-Cache before MMU marks
   * .sram.text Read-Only + Executable.
   */

  __asm__ volatile ("dsb sy\n\tic iallu\n\tdsb sy\n\tisb" ::: "memory");
}
#endif

/****************************************************************************
 * Public Functions
 ****************************************************************************/

void weak_function rk3588_memory_initialize(void)
{
  /* Default weak hook; board code may override if early DDR/SRAM init
   * is needed outside Jailhouse Stage-2.
   */
}

void weak_function rk3588_board_initialize(void)
{
  /* Default weak hook; board code may override for board-specific pinmux. */
}

void arm64_el_init(void)
{
  /* Jailhouse hands off in EL1h; no higher-EL setup is performed. */
}

void arm64_chip_boot(void)
{
#ifdef CONFIG_RK3588_JAILHOUSE_INMATE
  rk3588_sram_early_init();
#endif

  rk3588_memory_initialize();

  /* Map authorized I/O, SRAM, Shmem, and DDR, then enable Stage-1 MMU. */

  arm64_mmu_init(true);

#if defined(CONFIG_ARM64_PSCI) && !defined(CONFIG_RK3588_JAILHOUSE_INMATE)
  arm64_psci_init("smc");
#endif

  rk3588_board_initialize();

#ifdef USE_EARLYSERIALINIT
  arm64_earlyserialinit();
#endif
}

#if defined(CONFIG_NET) && !defined(CONFIG_NETDEV_LATEINIT)
void arm64_netinitialize(void)
{
  /* Network interfaces (GMAC0/GMAC1) belong to Linux Root Cell. */
}
#endif
