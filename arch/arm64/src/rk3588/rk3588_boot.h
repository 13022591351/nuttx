/****************************************************************************
 * arch/arm64/src/rk3588/rk3588_boot.h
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

#ifndef __ARCH_ARM64_SRC_RK3588_RK3588_BOOT_H
#define __ARCH_ARM64_SRC_RK3588_RK3588_BOOT_H

/****************************************************************************
 * Included Files
 ****************************************************************************/

#include <nuttx/config.h>

#ifndef __ASSEMBLY__
#  include <stddef.h>
#  include <stdint.h>
#  include <nuttx/compiler.h>
#endif

/****************************************************************************
 * Public Types & Data
 ****************************************************************************/

#ifndef __ASSEMBLY__

#undef EXTERN
#if defined(__cplusplus)
#  define EXTERN extern "C"
extern "C"
{
#else
#  define EXTERN extern
#endif

struct rk3588_amp_memmap_s
{
  uintptr_t ddr_base;
  uintptr_t ddr_end;
  size_t    ddr_size;
  uintptr_t pdma_nc_base;
  size_t    pdma_nc_size;
  uintptr_t sram_base;
  size_t    sram_size;
  uintptr_t sram_shmem_base;
  size_t    sram_shmem_size;
  uintptr_t shmem_linux_base;
  size_t    shmem_linux_size;
  uintptr_t shmem_peer_base;
  size_t    shmem_peer_size;
};

#ifdef CONFIG_RK3588_JAILHOUSE_INMATE
extern const struct rk3588_amp_memmap_s g_rk3588_amp_memmap;
#endif

/****************************************************************************
 * Public Function Prototypes
 ****************************************************************************/

void rk3588_memory_initialize(void);
void rk3588_board_initialize(void);

/* Configure an RK3588 IOMUX pin encoded via <arch/chip/pinmap.h>.
 * Under CONFIG_RK3588_JAILHOUSE_INMATE, the shared BUS_IOC/PMU_IOC pinmux
 * controller is owned by the Linux Root Cell pinctrl hog and is unmapped
 * in Stage-2, so this helper is an explicit no-op to prevent Stage-2 faults.
 */

static inline int rk3588_configpin(uint32_t pinset)
{
  UNUSED(pinset);
  return 0;
}

#undef EXTERN
#if defined(__cplusplus)
}
#endif

#endif /* __ASSEMBLY__ */
#endif /* __ARCH_ARM64_SRC_RK3588_RK3588_BOOT_H */
