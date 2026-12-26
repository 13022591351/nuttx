/****************************************************************************
 * arch/arm64/include/rk3588/irq.h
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

/* This file should never be included directly but, rather, only indirectly
 * through nuttx/irq.h
 */

#ifndef __ARCH_ARM64_INCLUDE_RK3588_IRQ_H
#define __ARCH_ARM64_INCLUDE_RK3588_IRQ_H

/****************************************************************************
 * Pre-processor Definitions
 ****************************************************************************/

/* Size the IRQ table to cover the highest SPI described by the RK3588 DT. */

#define NR_IRQS 512

/* ARMv8 Generic Timer PPI INTIDs */

#define RK3588_IRQ_ARCH_VTIMER       27   /* EL1 Virtual Timer (NuttX OS Tick) */
#define RK3588_IRQ_ARCH_PTIMER       30   /* EL1 NS Physical Timer (PX4 drv_hrt) */

/* GIC SPI interrupt IDs (INTID = GIC_SPI + 32) */

#define RK3588_IRQ_MBOX0_CH0         93   /* GIC_SPI 61 */
#define RK3588_IRQ_MBOX0_CH1         94   /* GIC_SPI 62 */
#define RK3588_IRQ_MBOX0_CH2         95   /* GIC_SPI 63 */
#define RK3588_IRQ_MBOX0_CH3         96   /* GIC_SPI 64 */

#define RK3588_IRQ_PCIE2X1L2_SYS     281  /* GIC_SPI 249 */
#define RK3588_IRQ_PCIE2X1L2_LEGACY  282  /* GIC_SPI 250 (Legacy INTx) */
#define RK3588_IRQ_PCIE2X1L2_PMC     283  /* GIC_SPI 251 */
#define RK3588_IRQ_PCIE2X1L2_MSG     284  /* GIC_SPI 252 */
#define RK3588_IRQ_PCIE2X1L2_CORR    285  /* GIC_SPI 253 */

#define RK3588_IRQ_SPI0              358  /* GIC_SPI 326 */
#define RK3588_IRQ_SPI1              359  /* GIC_SPI 327 */
#define RK3588_IRQ_SPI2              360  /* GIC_SPI 328 */
#define RK3588_IRQ_SPI3              361  /* GIC_SPI 329 */
#define RK3588_IRQ_SPI4              362  /* GIC_SPI 330 */

#define RK3588_IRQ_UART0             363  /* GIC_SPI 331 */
#define RK3588_IRQ_UART1             364  /* GIC_SPI 332 */
#define RK3588_IRQ_UART2             365  /* GIC_SPI 333 */
#define RK3588_IRQ_UART3             366  /* GIC_SPI 334 */
#define RK3588_IRQ_UART4             367  /* GIC_SPI 335 */
#define RK3588_IRQ_UART5             368  /* GIC_SPI 336 */
#define RK3588_IRQ_UART6             369  /* GIC_SPI 337 */
#define RK3588_IRQ_UART7             370  /* GIC_SPI 338 */
#define RK3588_IRQ_UART8             371  /* GIC_SPI 339 */
#define RK3588_IRQ_UART9             372  /* GIC_SPI 340 */

#endif /* __ARCH_ARM64_INCLUDE_RK3588_IRQ_H */
