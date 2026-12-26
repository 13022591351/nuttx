/****************************************************************************
 * arch/arm64/src/rk3588/rk3588_serial.c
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

#if defined(CONFIG_RK3588_UART) || defined(CONFIG_16550_UART)

#include <nuttx/serial/uart_16550.h>
#include "arm64_internal.h"

#if defined(CONFIG_RK3588_UART)

#include <sys/param.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>

#include <nuttx/arch.h>
#include <nuttx/irq.h>
#include <nuttx/serial/serial.h>
#include <arch/board/board.h>
#include <arch/chip/chip.h>
#include <arch/chip/irq.h>

#include "rk3588_boot.h"
#include "rk3588_serial.h"

/****************************************************************************
 * Pre-processor Definitions
 ****************************************************************************/

/* Compile-time board.h IOMUX pin validation for every enabled RK3588 UART */

#ifdef CONFIG_RK3588_UART0
#  if !defined(PIN_UART0_RX) || !defined(PIN_UART0_TX)
#    error "CONFIG_RK3588_UART0 requires PIN_UART0_RX and PIN_UART0_TX in board.h"
#  endif
#  if (RK3588_PIN_PERIPH(PIN_UART0_RX) != RK3588_PERIPH_UART0) || \
      (RK3588_PIN_PERIPH(PIN_UART0_TX) != RK3588_PERIPH_UART0)
#    error "PIN_UART0_RX/TX must select a valid UART0 pin in pinmap.h"
#  endif
#  ifndef RK3588_UART0_CLKIN
#    define RK3588_UART0_CLKIN RK3588_UART_CLK_DEFAULT
#  endif
#endif

#ifdef CONFIG_RK3588_UART1
#  if !defined(PIN_UART1_RX) || !defined(PIN_UART1_TX)
#    error "CONFIG_RK3588_UART1 requires PIN_UART1_RX and PIN_UART1_TX in board.h"
#  endif
#  if (RK3588_PIN_PERIPH(PIN_UART1_RX) != RK3588_PERIPH_UART1) || \
      (RK3588_PIN_PERIPH(PIN_UART1_TX) != RK3588_PERIPH_UART1)
#    error "PIN_UART1_RX/TX must select a valid UART1 pin in pinmap.h"
#  endif
#  ifndef RK3588_UART1_CLKIN
#    define RK3588_UART1_CLKIN RK3588_UART_CLK_DEFAULT
#  endif
#endif

#ifdef CONFIG_RK3588_UART2
#  if !defined(PIN_UART2_RX) || !defined(PIN_UART2_TX)
#    error "CONFIG_RK3588_UART2 requires PIN_UART2_RX and PIN_UART2_TX in board.h"
#  endif
#  if (RK3588_PIN_PERIPH(PIN_UART2_RX) != RK3588_PERIPH_UART2) || \
      (RK3588_PIN_PERIPH(PIN_UART2_TX) != RK3588_PERIPH_UART2)
#    error "PIN_UART2_RX/TX must select a valid UART2 pin in pinmap.h"
#  endif
#  ifndef RK3588_UART2_CLKIN
#    define RK3588_UART2_CLKIN RK3588_UART_CLK_DEFAULT
#  endif
#endif

#ifdef CONFIG_RK3588_UART3
#  if !defined(PIN_UART3_RX) || !defined(PIN_UART3_TX)
#    error "CONFIG_RK3588_UART3 requires PIN_UART3_RX and PIN_UART3_TX in board.h"
#  endif
#  if (RK3588_PIN_PERIPH(PIN_UART3_RX) != RK3588_PERIPH_UART3) || \
      (RK3588_PIN_PERIPH(PIN_UART3_TX) != RK3588_PERIPH_UART3)
#    error "PIN_UART3_RX/TX must select a valid UART3 pin in pinmap.h"
#  endif
#  ifndef RK3588_UART3_CLKIN
#    define RK3588_UART3_CLKIN RK3588_UART_CLK_DEFAULT
#  endif
#endif

#ifdef CONFIG_RK3588_UART4
#  if !defined(PIN_UART4_RX) || !defined(PIN_UART4_TX)
#    error "CONFIG_RK3588_UART4 requires PIN_UART4_RX and PIN_UART4_TX in board.h"
#  endif
#  if (RK3588_PIN_PERIPH(PIN_UART4_RX) != RK3588_PERIPH_UART4) || \
      (RK3588_PIN_PERIPH(PIN_UART4_TX) != RK3588_PERIPH_UART4)
#    error "PIN_UART4_RX/TX must select a valid UART4 pin in pinmap.h"
#  endif
#  ifndef RK3588_UART4_CLKIN
#    define RK3588_UART4_CLKIN RK3588_UART_CLK_DEFAULT
#  endif
#endif

#ifdef CONFIG_RK3588_UART5
#  if !defined(PIN_UART5_RX) || !defined(PIN_UART5_TX)
#    error "CONFIG_RK3588_UART5 requires PIN_UART5_RX and PIN_UART5_TX in board.h"
#  endif
#  if (RK3588_PIN_PERIPH(PIN_UART5_RX) != RK3588_PERIPH_UART5) || \
      (RK3588_PIN_PERIPH(PIN_UART5_TX) != RK3588_PERIPH_UART5)
#    error "PIN_UART5_RX/TX must select a valid UART5 pin in pinmap.h"
#  endif
#  ifndef RK3588_UART5_CLKIN
#    define RK3588_UART5_CLKIN RK3588_UART_CLK_DEFAULT
#  endif
#endif

#ifdef CONFIG_RK3588_UART6
#  if !defined(PIN_UART6_RX) || !defined(PIN_UART6_TX)
#    error "CONFIG_RK3588_UART6 requires PIN_UART6_RX and PIN_UART6_TX in board.h"
#  endif
#  if (RK3588_PIN_PERIPH(PIN_UART6_RX) != RK3588_PERIPH_UART6) || \
      (RK3588_PIN_PERIPH(PIN_UART6_TX) != RK3588_PERIPH_UART6)
#    error "PIN_UART6_RX/TX must select a valid UART6 pin in pinmap.h"
#  endif
#  ifndef RK3588_UART6_CLKIN
#    define RK3588_UART6_CLKIN RK3588_UART_CLK_DEFAULT
#  endif
#endif

#ifdef CONFIG_RK3588_UART7
#  if !defined(PIN_UART7_RX) || !defined(PIN_UART7_TX)
#    error "CONFIG_RK3588_UART7 requires PIN_UART7_RX and PIN_UART7_TX in board.h"
#  endif
#  if (RK3588_PIN_PERIPH(PIN_UART7_RX) != RK3588_PERIPH_UART7) || \
      (RK3588_PIN_PERIPH(PIN_UART7_TX) != RK3588_PERIPH_UART7)
#    error "PIN_UART7_RX/TX must select a valid UART7 pin in pinmap.h"
#  endif
#  ifndef RK3588_UART7_CLKIN
#    define RK3588_UART7_CLKIN RK3588_UART_CLK_DEFAULT
#  endif
#endif

#ifdef CONFIG_RK3588_UART8
#  if !defined(PIN_UART8_RX) || !defined(PIN_UART8_TX)
#    error "CONFIG_RK3588_UART8 requires PIN_UART8_RX and PIN_UART8_TX in board.h"
#  endif
#  if (RK3588_PIN_PERIPH(PIN_UART8_RX) != RK3588_PERIPH_UART8) || \
      (RK3588_PIN_PERIPH(PIN_UART8_TX) != RK3588_PERIPH_UART8)
#    error "PIN_UART8_RX/TX must select a valid UART8 pin in pinmap.h"
#  endif
#  ifndef RK3588_UART8_CLKIN
#    define RK3588_UART8_CLKIN RK3588_UART_CLK_DEFAULT
#  endif
#endif

#ifdef CONFIG_RK3588_UART9
#  if !defined(PIN_UART9_RX) || !defined(PIN_UART9_TX)
#    error "CONFIG_RK3588_UART9 requires PIN_UART9_RX and PIN_UART9_TX in board.h"
#  endif
#  if (RK3588_PIN_PERIPH(PIN_UART9_RX) != RK3588_PERIPH_UART9) || \
      (RK3588_PIN_PERIPH(PIN_UART9_TX) != RK3588_PERIPH_UART9)
#    error "PIN_UART9_RX/TX must select a valid UART9 pin in pinmap.h"
#  endif
#  ifndef RK3588_UART9_CLKIN
#    define RK3588_UART9_CLKIN RK3588_UART_CLK_DEFAULT
#  endif
#endif

/* Helper macro to declare one RK3588 DW-APB 16550 UART instance */

#define RK3588_DEFINE_UART(n, base_addr, irq_num, clk_hz, \
                           baud_val, bits_val, par_val, stop2_val, \
                           rxsz, txsz) \
  static char g_rk3588_uart##n##_rxbuf[rxsz]; \
  static char g_rk3588_uart##n##_txbuf[txsz]; \
  static struct u16550_s g_rk3588_uart##n##_priv = \
  { \
    .ops       = &g_rk3588_u16550_ops, \
    .uartbase  = (base_addr), \
    .regincr   = 1u, \
    .baud      = (baud_val), \
    .uartclk   = (clk_hz), \
    .irq       = (irq_num), \
    .parity    = (par_val), \
    .bits      = (bits_val), \
    .stopbits2 = ((stop2_val) != 0), \
    .rxtrigger = 1u, \
  }; \
  static uart_dev_t g_rk3588_uart##n##_port = \
  { \
    .recv = \
    { \
      .size   = (rxsz), \
      .buffer = g_rk3588_uart##n##_rxbuf, \
    }, \
    .xmit = \
    { \
      .size   = (txsz), \
      .buffer = g_rk3588_uart##n##_txbuf, \
    }, \
    .priv = &g_rk3588_uart##n##_priv, \
  }

/****************************************************************************
 * Private Function Prototypes
 ****************************************************************************/

static uart_datawidth_t rk3588_u16550_getreg(FAR struct u16550_s *priv,
                                             unsigned int offset);
static void rk3588_u16550_putreg(FAR struct u16550_s *priv,
                                 unsigned int offset,
                                 uart_datawidth_t value);

/****************************************************************************
 * Private Data
 ****************************************************************************/

static const struct u16550_ops_s g_rk3588_u16550_ops =
{
  .isr    = u16550_interrupt,
  .getreg = rk3588_u16550_getreg,
  .putreg = rk3588_u16550_putreg,
};

#ifdef CONFIG_RK3588_UART0
RK3588_DEFINE_UART(0, RK3588_UART0_BASE, RK3588_IRQ_UART0,
                   RK3588_UART0_CLKIN, CONFIG_UART0_BAUD, CONFIG_UART0_BITS,
                   CONFIG_UART0_PARITY, CONFIG_UART0_2STOP,
                   CONFIG_UART0_RXBUFSIZE, CONFIG_UART0_TXBUFSIZE);
#endif
#ifdef CONFIG_RK3588_UART1
RK3588_DEFINE_UART(1, RK3588_UART1_BASE, RK3588_IRQ_UART1,
                   RK3588_UART1_CLKIN, CONFIG_UART1_BAUD, CONFIG_UART1_BITS,
                   CONFIG_UART1_PARITY, CONFIG_UART1_2STOP,
                   CONFIG_UART1_RXBUFSIZE, CONFIG_UART1_TXBUFSIZE);
#endif
#ifdef CONFIG_RK3588_UART2
RK3588_DEFINE_UART(2, RK3588_UART2_BASE, RK3588_IRQ_UART2,
                   RK3588_UART2_CLKIN, CONFIG_UART2_BAUD, CONFIG_UART2_BITS,
                   CONFIG_UART2_PARITY, CONFIG_UART2_2STOP,
                   CONFIG_UART2_RXBUFSIZE, CONFIG_UART2_TXBUFSIZE);
#endif
#ifdef CONFIG_RK3588_UART3
RK3588_DEFINE_UART(3, RK3588_UART3_BASE, RK3588_IRQ_UART3,
                   RK3588_UART3_CLKIN, CONFIG_UART3_BAUD, CONFIG_UART3_BITS,
                   CONFIG_UART3_PARITY, CONFIG_UART3_2STOP,
                   CONFIG_UART3_RXBUFSIZE, CONFIG_UART3_TXBUFSIZE);
#endif
#ifdef CONFIG_RK3588_UART4
RK3588_DEFINE_UART(4, RK3588_UART4_BASE, RK3588_IRQ_UART4,
                   RK3588_UART4_CLKIN, CONFIG_UART4_BAUD, CONFIG_UART4_BITS,
                   CONFIG_UART4_PARITY, CONFIG_UART4_2STOP,
                   CONFIG_UART4_RXBUFSIZE, CONFIG_UART4_TXBUFSIZE);
#endif
#ifdef CONFIG_RK3588_UART5
RK3588_DEFINE_UART(5, RK3588_UART5_BASE, RK3588_IRQ_UART5,
                   RK3588_UART5_CLKIN, CONFIG_UART5_BAUD, CONFIG_UART5_BITS,
                   CONFIG_UART5_PARITY, CONFIG_UART5_2STOP,
                   CONFIG_UART5_RXBUFSIZE, CONFIG_UART5_TXBUFSIZE);
#endif
#ifdef CONFIG_RK3588_UART6
RK3588_DEFINE_UART(6, RK3588_UART6_BASE, RK3588_IRQ_UART6,
                   RK3588_UART6_CLKIN, CONFIG_UART6_BAUD, CONFIG_UART6_BITS,
                   CONFIG_UART6_PARITY, CONFIG_UART6_2STOP,
                   CONFIG_UART6_RXBUFSIZE, CONFIG_UART6_TXBUFSIZE);
#endif
#ifdef CONFIG_RK3588_UART7
RK3588_DEFINE_UART(7, RK3588_UART7_BASE, RK3588_IRQ_UART7,
                   RK3588_UART7_CLKIN, CONFIG_UART7_BAUD, CONFIG_UART7_BITS,
                   CONFIG_UART7_PARITY, CONFIG_UART7_2STOP,
                   CONFIG_UART7_RXBUFSIZE, CONFIG_UART7_TXBUFSIZE);
#endif
#ifdef CONFIG_RK3588_UART8
RK3588_DEFINE_UART(8, RK3588_UART8_BASE, RK3588_IRQ_UART8,
                   RK3588_UART8_CLKIN, CONFIG_UART8_BAUD, CONFIG_UART8_BITS,
                   CONFIG_UART8_PARITY, CONFIG_UART8_2STOP,
                   CONFIG_UART8_RXBUFSIZE, CONFIG_UART8_TXBUFSIZE);
#endif
#ifdef CONFIG_RK3588_UART9
RK3588_DEFINE_UART(9, RK3588_UART9_BASE, RK3588_IRQ_UART9,
                   RK3588_UART9_CLKIN, CONFIG_UART9_BAUD, CONFIG_UART9_BITS,
                   CONFIG_UART9_PARITY, CONFIG_UART9_2STOP,
                   CONFIG_UART9_RXBUFSIZE, CONFIG_UART9_TXBUFSIZE);
#endif

/* Console selection */

#if defined(CONFIG_UART0_SERIAL_CONSOLE) && defined(CONFIG_RK3588_UART0)
#  define CONSOLE_DEV g_rk3588_uart0_port
#elif defined(CONFIG_UART1_SERIAL_CONSOLE) && defined(CONFIG_RK3588_UART1)
#  define CONSOLE_DEV g_rk3588_uart1_port
#elif defined(CONFIG_UART2_SERIAL_CONSOLE) && defined(CONFIG_RK3588_UART2)
#  define CONSOLE_DEV g_rk3588_uart2_port
#elif defined(CONFIG_UART3_SERIAL_CONSOLE) && defined(CONFIG_RK3588_UART3)
#  define CONSOLE_DEV g_rk3588_uart3_port
#elif defined(CONFIG_UART4_SERIAL_CONSOLE) && defined(CONFIG_RK3588_UART4)
#  define CONSOLE_DEV g_rk3588_uart4_port
#elif defined(CONFIG_UART5_SERIAL_CONSOLE) && defined(CONFIG_RK3588_UART5)
#  define CONSOLE_DEV g_rk3588_uart5_port
#elif defined(CONFIG_UART6_SERIAL_CONSOLE) && defined(CONFIG_RK3588_UART6)
#  define CONSOLE_DEV g_rk3588_uart6_port
#elif defined(CONFIG_UART7_SERIAL_CONSOLE) && defined(CONFIG_RK3588_UART7)
#  define CONSOLE_DEV g_rk3588_uart7_port
#elif defined(CONFIG_UART8_SERIAL_CONSOLE) && defined(CONFIG_RK3588_UART8)
#  define CONSOLE_DEV g_rk3588_uart8_port
#elif defined(CONFIG_UART9_SERIAL_CONSOLE) && defined(CONFIG_RK3588_UART9)
#  define CONSOLE_DEV g_rk3588_uart9_port
#endif

struct rk3588_uart_entry_s
{
  FAR uart_dev_t *dev;
  uint32_t        rx_pin;
  uint32_t        tx_pin;
};

static const struct rk3588_uart_entry_s g_rk3588_uarts[] =
{
#ifdef CONFIG_RK3588_UART0
  { &g_rk3588_uart0_port, PIN_UART0_RX, PIN_UART0_TX },
#endif
#ifdef CONFIG_RK3588_UART1
  { &g_rk3588_uart1_port, PIN_UART1_RX, PIN_UART1_TX },
#endif
#ifdef CONFIG_RK3588_UART2
  { &g_rk3588_uart2_port, PIN_UART2_RX, PIN_UART2_TX },
#endif
#ifdef CONFIG_RK3588_UART3
  { &g_rk3588_uart3_port, PIN_UART3_RX, PIN_UART3_TX },
#endif
#ifdef CONFIG_RK3588_UART4
  { &g_rk3588_uart4_port, PIN_UART4_RX, PIN_UART4_TX },
#endif
#ifdef CONFIG_RK3588_UART5
  { &g_rk3588_uart5_port, PIN_UART5_RX, PIN_UART5_TX },
#endif
#ifdef CONFIG_RK3588_UART6
  { &g_rk3588_uart6_port, PIN_UART6_RX, PIN_UART6_TX },
#endif
#ifdef CONFIG_RK3588_UART7
  { &g_rk3588_uart7_port, PIN_UART7_RX, PIN_UART7_TX },
#endif
#ifdef CONFIG_RK3588_UART8
  { &g_rk3588_uart8_port, PIN_UART8_RX, PIN_UART8_TX },
#endif
#ifdef CONFIG_RK3588_UART9
  { &g_rk3588_uart9_port, PIN_UART9_RX, PIN_UART9_TX },
#endif
};

/****************************************************************************
 * Private Functions
 ****************************************************************************/

static uart_datawidth_t rk3588_u16550_getreg(FAR struct u16550_s *priv,
                                             unsigned int offset)
{
  uintptr_t addr = (uintptr_t)priv->uartbase + offset;

  return *((FAR volatile uart_datawidth_t *)addr);
}

static void rk3588_u16550_putreg(FAR struct u16550_s *priv,
                                 unsigned int offset,
                                 uart_datawidth_t value)
{
  uintptr_t addr = (uintptr_t)priv->uartbase + offset;

  *((FAR volatile uart_datawidth_t *)addr) = value;
}

/****************************************************************************
 * Public Functions
 ****************************************************************************/

void arm64_earlyserialinit(void)
{
  size_t i;

  for (i = 0; i < nitems(g_rk3588_uarts); i++)
    {
      (void)rk3588_configpin(g_rk3588_uarts[i].rx_pin);
      (void)rk3588_configpin(g_rk3588_uarts[i].tx_pin);
      (void)u16550_bind(g_rk3588_uarts[i].dev);
    }

#ifdef CONSOLE_DEV
  CONSOLE_DEV.isconsole = true;
#  if !defined(CONFIG_16550_SUPRESS_INITIAL_CONFIG) && \
      !defined(CONFIG_16550_SUPRESS_CONFIG)
  CONSOLE_DEV.ops->setup(&CONSOLE_DEV);
#  endif
#endif
}

void arm64_serialinit(void)
{
  char devname[16];
  unsigned int minor = 0;
  size_t i;

  for (i = 0; i < nitems(g_rk3588_uarts); i++)
    {
      FAR struct u16550_s *priv =
        (FAR struct u16550_s *)g_rk3588_uarts[i].dev->priv;

      if (g_rk3588_uarts[i].dev->ops == NULL)
        {
          (void)u16550_bind(g_rk3588_uarts[i].dev);
        }

#ifdef CONFIG_ARCH_HAVE_IRQTRIGGER
      (void)up_set_irq_type(priv->irq, IRQ_HIGH_LEVEL);
#else
      UNUSED(priv);
#endif
    }

#ifdef CONSOLE_DEV
  uart_register("/dev/console", &CONSOLE_DEV);
  uart_register("/dev/ttyS0", &CONSOLE_DEV);
  minor = 1;
#endif

  for (i = 0; i < nitems(g_rk3588_uarts); i++)
    {
#ifdef CONSOLE_DEV
      if (g_rk3588_uarts[i].dev == &CONSOLE_DEV)
        {
          continue;
        }
#endif

      snprintf(devname, sizeof(devname), "/dev/ttyS%u", minor++);
      uart_register(devname, g_rk3588_uarts[i].dev);
    }
}

void rk3588_console_reattach_irq(void)
{
#ifdef CONSOLE_DEV
  FAR struct u16550_s *priv = (FAR struct u16550_s *)CONSOLE_DEV.priv;

  (void)irq_attach(priv->irq, priv->ops->isr, &CONSOLE_DEV);
  up_enable_irq(priv->irq);
#endif
}

#ifdef CONSOLE_DEV
void up_putc(int ch)
{
  FAR struct u16550_s *priv = (FAR struct u16550_s *)CONSOLE_DEV.priv;

  u16550_putc(priv, ch);
}
#endif

#elif defined(CONFIG_16550_UART)

void arm64_earlyserialinit(void)
{
  u16550_earlyserialinit();
}

void arm64_serialinit(void)
{
  u16550_serialinit();
}

#endif /* CONFIG_RK3588_UART / CONFIG_16550_UART */
#endif /* CONFIG_RK3588_UART || CONFIG_16550_UART */
