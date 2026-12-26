/****************************************************************************
 * arch/arm64/src/rk3588/hardware/rk3588_memorymap.h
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

#ifndef __ARCH_ARM64_SRC_RK3588_HARDWARE_RK3588_MEMORYMAP_H
#define __ARCH_ARM64_SRC_RK3588_HARDWARE_RK3588_MEMORYMAP_H

/****************************************************************************
 * Pre-processor Definitions
 ****************************************************************************/

#ifdef __ASSEMBLY__
#  define RK3588_ADDR_UL(x)   x
#  define RK3588_ADDR_ULL(x)  x
#else
#  define RK3588_ADDR_UL(x)   x##UL
#  define RK3588_ADDR_ULL(x)  x##ULL
#endif

/* Synopsys DesignWare APB UARTs (4 KB MMIO page each) */

#define RK3588_UART0_BASE          RK3588_ADDR_UL(0xfdd50000)
#define RK3588_UART1_BASE          RK3588_ADDR_UL(0xfeb40000)
#define RK3588_UART2_BASE          RK3588_ADDR_UL(0xfeb50000)
#define RK3588_UART3_BASE          RK3588_ADDR_UL(0xfeb60000)
#define RK3588_UART4_BASE          RK3588_ADDR_UL(0xfeb70000)
#define RK3588_UART5_BASE          RK3588_ADDR_UL(0xfeb80000)
#define RK3588_UART6_BASE          RK3588_ADDR_UL(0xfeb90000)
#define RK3588_UART7_BASE          RK3588_ADDR_UL(0xfeba0000)
#define RK3588_UART8_BASE          RK3588_ADDR_UL(0xfebb0000)
#define RK3588_UART9_BASE          RK3588_ADDR_UL(0xfebc0000)
#define RK3588_UART_MMU_SIZE       RK3588_ADDR_UL(0x00001000)

/* Rockchip SPI Master Controllers (4 KB MMIO page each) */

#define RK3588_SPI0_BASE           RK3588_ADDR_UL(0xfeb00000)
#define RK3588_SPI1_BASE           RK3588_ADDR_UL(0xfeb10000)
#define RK3588_SPI2_BASE           RK3588_ADDR_UL(0xfeb20000)
#define RK3588_SPI3_BASE           RK3588_ADDR_UL(0xfeb30000)
#define RK3588_SPI4_BASE           RK3588_ADDR_UL(0xfecb0000)
#define RK3588_SPI_MMU_SIZE        RK3588_ADDR_UL(0x00001000)

/* Rockchip Hardware Mailboxes (4 KB MMIO page each).
 * WARNING: NEVER touch mailbox1 (0xfec70000) -- its pclk_mailbox1 is gated
 * on hardware and will bus-hang/fault on access.
 */

#define RK3588_MAILBOX0_BASE       RK3588_ADDR_UL(0xfec60000)
#define RK3588_MAILBOX2_BASE       RK3588_ADDR_UL(0xfece0000)
#define RK3588_MAILBOX_MMU_SIZE    RK3588_ADDR_UL(0x00001000)

/* RK3588 PCIe 2.0 x1 Lane2 (pcie2x1l2) Root Complex & Combo PHY0 MMIO */

#define RK3588_PCIE2X1L2_APB_BASE  RK3588_ADDR_UL(0xfe190000)
#define RK3588_PCIE2X1L2_APB_SIZE  RK3588_ADDR_UL(0x00010000)
#define RK3588_COMBPHY0_PS_BASE    RK3588_ADDR_UL(0xfee00000)
#define RK3588_COMBPHY0_PS_SIZE    RK3588_ADDR_UL(0x00010000)
#define RK3588_PCIE2X1L2_DBI_BASE  RK3588_ADDR_ULL(0xa41000000)
#define RK3588_PCIE2X1L2_DBI_SIZE  RK3588_ADDR_UL(0x00400000)
#define RK3588_PCIE2X1L2_BAR_BASE  RK3588_ADDR_UL(0xf4000000)
#define RK3588_PCIE2X1L2_BAR_SIZE  RK3588_ADDR_UL(0x01000000)

#endif /* __ARCH_ARM64_SRC_RK3588_HARDWARE_RK3588_MEMORYMAP_H */
