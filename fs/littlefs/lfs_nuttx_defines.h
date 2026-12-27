/****************************************************************************
 * fs/littlefs/lfs_nuttx_defines.h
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

#include <nuttx/debug.h>

#include "fs_heap.h"

/****************************************************************************
 * Pre-processor Definitions
 ****************************************************************************/

#define LFS_TRACE finfo
#define LFS_DEBUG finfo
#define LFS_WARN fwarn
#define LFS_ERROR ferr

#define LFS_ASSERT DEBUGASSERT

#ifdef CONFIG_ARCH_DCACHE
#  define LFS_DMA_ALIGN      64U
#  define LFS_DMA_ROUND(sz)  ((((size_t)(sz) > 0U ? (size_t)(sz) : 1U) + (LFS_DMA_ALIGN - 1U)) & ~(size_t)(LFS_DMA_ALIGN - 1U))
#  define LFS_MALLOC(sz)     fs_heap_memalign(LFS_DMA_ALIGN, LFS_DMA_ROUND(sz))
#else
#  define LFS_MALLOC(sz)     fs_heap_malloc(sz)
#endif
#define LFS_FREE(p) fs_heap_free(p)
