/****************************************************************************
 * arch/arm64/include/rk3588/chip.h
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

#ifndef __ARCH_ARM64_INCLUDE_RK3588_CHIP_H
#define __ARCH_ARM64_INCLUDE_RK3588_CHIP_H

/****************************************************************************
 * Included Files
 ****************************************************************************/

#include <nuttx/config.h>
#include <arch/chip/pinmap.h>

/****************************************************************************
 * Pre-processor Definitions
 ****************************************************************************/

/* Rockchip RK3588 / RK3588J GIC-600 (GICv3) base addresses */

#define CONFIG_GICD_BASE              0xfe600000UL
#define CONFIG_GICD_SIZE              0x00010000UL
#define CONFIG_GICR_BASE              0xfe680000UL
#define CONFIG_GICR_SIZE              0x00100000UL
#define CONFIG_GICR_OFFSET            0x00020000UL
#define RK3588_GICR_SELF_SIZE         0x00020000UL

/* RK3588 24 MHz ARMv8 Generic Timer frequency */

#define RK3588_TIMER_FREQ_HZ          24000000ULL
#define RK3588_TIMER_TICKS_PER_US     24ULL

#if defined(CONFIG_RK3588_JAILHOUSE_INMATE)
#  ifndef CONFIG_RK3588_AMP_CORE_ID
#    error "RK3588_JAILHOUSE_INMATE requires CONFIG_RK3588_AMP_CORE_ID (0..7)"
#  endif

#  define RK3588_AMP_CORE_ID          CONFIG_RK3588_AMP_CORE_ID
#  define CONFIG_ARM64_EXPECTED_MPID  (CONFIG_RK3588_AMP_CORE_ID << 8)
#  define RK3588_GICR_SELF_BASE \
     (CONFIG_GICR_BASE + ((unsigned long)CONFIG_RK3588_AMP_CORE_ID * \
                          CONFIG_GICR_OFFSET))
#  define GICR_SELF_BASE              RK3588_GICR_SELF_BASE
#endif

#ifdef __ASSEMBLY__
#  define CONFIG_RAMBANK1_ADDR        CONFIG_RAM_START
#  define CONFIG_RAMBANK1_SIZE        CONFIG_RAM_SIZE
#  define CONFIG_LOAD_BASE            CONFIG_RAM_START
#else
#  define CONFIG_RAMBANK1_ADDR        ((uintptr_t)CONFIG_RAM_START)
#  define CONFIG_RAMBANK1_SIZE        ((size_t)CONFIG_RAM_SIZE)
#  define CONFIG_LOAD_BASE            ((uintptr_t)CONFIG_RAM_START)
#endif

/* RK3588 is an ARMv8.2-A DynamIQ SoC (MT=1): core number 0..7 lives in Aff1
 * (MPIDR_EL1[15:8]), while Aff0 ([7:0]) is 0 on all 8 cores.
 */

#define MPID_TO_CORE(mpid)            (((mpid) >> 8) & 0xff)
#define MPID_TO_CLUSTER_ID(mpid)      ((mpid) & ~0xffUL)

/****************************************************************************
 * Assembly Macros
 ****************************************************************************/

#ifdef __ASSEMBLY__

.macro  get_cpu_id xreg0
  mrs    \xreg0, mpidr_el1
  ubfx   \xreg0, \xreg0, #8, #8
.endm

#endif /* __ASSEMBLY__ */

#endif /* __ARCH_ARM64_INCLUDE_RK3588_CHIP_H */
