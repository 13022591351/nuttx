/****************************************************************************
 * arch/arm64/src/rk3588/rk3588_allocateheap.c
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

#ifdef CONFIG_RK3588_JAILHOUSE_INMATE

#include <sys/types.h>
#include <stdint.h>

#include <nuttx/arch.h>
#include <nuttx/debug.h>

#include "arm64_internal.h"
#include "rk3588_boot.h"

/****************************************************************************
 * Public Functions
 ****************************************************************************/

/****************************************************************************
 * Name: up_allocate_heap
 *
 * Description:
 *   Override the weak arm64_allocateheap implementation so that RK3588
 *   Jailhouse inmates bound their cacheable main heap strictly to the
 *   linker-script-defined DDR region (_eddr), excluding any trailing
 *   MT_NORMAL_NC DMA carveout (PDMA_NC).
 *
 ****************************************************************************/

#ifndef CONFIG_BUILD_KERNEL
void up_allocate_heap(void **heap_start, size_t *heap_size)
{
  const uintptr_t ram_end = g_rk3588_amp_memmap.ddr_end;

  *heap_start = g_idle_topstack;
  *heap_size  = ram_end - (uintptr_t)g_idle_topstack;
  sinfo("heap_start=0x%p, heap_size=0x%" PRIx64 "\n",
        *heap_start, (uint64_t)*heap_size);
}
#endif

#endif /* CONFIG_RK3588_JAILHOUSE_INMATE */
