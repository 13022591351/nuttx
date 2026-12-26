/****************************************************************************
 * arch/arm64/src/rk3588/rk3588_lowputc.S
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
 ****************************************************************************
 *
 * DESCRIPTION
 *   Early DesignWare APB UART output for RK3588 / RK3588J.
 *   Console UART base, clock, and baudrate are resolved automatically from
 *   rk3588_serial.h (CONFIG_UARTx_SERIAL_CONSOLE / board.h or legacy 16550).
 *
 ****************************************************************************/

#include <nuttx/config.h>

#include "arm64_macro.inc"
#include "rk3588_serial.h"

    .file    "rk3588_lowputc.S"

#define CONSOLE_UART_BASE   RK3588_CONSOLE_UART_BASE
#define UART_THR_OFF        0x00
#define UART_DLL_OFF        0x00
#define UART_DLM_OFF        0x04
#define UART_IER_OFF        0x04
#define UART_FCR_OFF        0x08
#define UART_LCR_OFF        0x0c
#define UART_MCR_OFF        0x10
#define UART_LSR_OFF        0x14
#define UART_USR_OFF        0x7c
#define UART_LSR_THRE       (1 << 5)
#define UART_USR_BUSY       (1 << 0)

#if defined(CONFIG_RK3588_JAILHOUSE_INMATE) && (CONSOLE_UART_BASE != 0)
#  define EARLY_UART_DIV    ((RK3588_CONSOLE_UART_CLOCK + \
                             (8 * RK3588_CONSOLE_UART_BAUD)) / \
                             (16 * RK3588_CONSOLE_UART_BAUD))
#endif

.macro early_uart_ready xb, wt
1:
    ldr     \wt, [\xb, #UART_LSR_OFF]
    tst     \wt, #UART_LSR_THRE
    b.eq    1b
.endm

.macro early_uart_transmit xb, wt
    str     \wt, [\xb, #UART_THR_OFF]
.endm

GTEXT(arm64_earlyprintinit)
SECTION_FUNC(text, arm64_earlyprintinit)
#if defined(CONFIG_RK3588_JAILHOUSE_INMATE) && (CONSOLE_UART_BASE != 0)
    ldr     x15, =CONSOLE_UART_BASE
    /* Mask UART interrupts */
    str     wzr, [x15, #UART_IER_OFF]
    /* Wait for DW-UART idle (USR[0] == 0) before writing LCR (bounded) */
    mov     w3, #0x10000
1:
    ldr     w2, [x15, #UART_USR_OFF]
    tst     w2, #UART_USR_BUSY
    b.eq    2f
    subs    w3, w3, #1
    b.ne    1b
2:
    /* Program DLAB=1, 8N1 (0x83) */
    mov     w2, #0x83
    str     w2, [x15, #UART_LCR_OFF]
    /* Program DLL & DLM */
    mov     w2, #(EARLY_UART_DIV & 0xff)
    str     w2, [x15, #UART_DLL_OFF]
    mov     w2, #((EARLY_UART_DIV >> 8) & 0xff)
    str     w2, [x15, #UART_DLM_OFF]
    /* Wait for DW-UART idle (USR[0] == 0) before clearing DLAB (bounded) */
    mov     w3, #0x10000
3:
    ldr     w2, [x15, #UART_USR_OFF]
    tst     w2, #UART_USR_BUSY
    b.eq    4f
    subs    w3, w3, #1
    b.ne    3b
4:
    /* Clear DLAB, keep 8N1 (0x03) */
    mov     w2, #0x03
    str     w2, [x15, #UART_LCR_OFF]
    /* Enable and reset TX/RX FIFOs */
    mov     w2, #0x07
    str     w2, [x15, #UART_FCR_OFF]
    /* Clear MCR (no loopback, DTR/RTS idle) */
    str     wzr, [x15, #UART_MCR_OFF]
#endif
    ret

GTEXT(arm64_lowputc)
SECTION_FUNC(text, arm64_lowputc)
#if (CONSOLE_UART_BASE != 0)
    ldr     x15, =CONSOLE_UART_BASE
    early_uart_ready x15, w2
    early_uart_transmit x15, w0
#endif
    ret
