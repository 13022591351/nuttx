/****************************************************************************
 * arch/arm64/src/rk3588/rk3588_spi.c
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

#ifdef CONFIG_RK3588_SPI

#include <errno.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include <nuttx/arch.h>
#include <nuttx/clock.h>
#include <nuttx/compiler.h>
#include <nuttx/irq.h>
#include <nuttx/mutex.h>
#include <nuttx/semaphore.h>
#include <nuttx/spi/spi.h>
#include <arch/board/board.h>
#include <arch/chip/chip.h>
#include <arch/chip/irq.h>

#include "arm64_arch.h"
#include "hardware/rk3588_memorymap.h"
#include "rk3588_boot.h"
#include "rk3588_spi.h"

/****************************************************************************
 * Pre-processor Definitions
 ****************************************************************************/

#ifdef RK3588_SPI_CLK_FREQUENCY
#  define RK3588_SPI_SRC_FREQ_HZ     RK3588_SPI_CLK_FREQUENCY
#else
#  define RK3588_SPI_SRC_FREQ_HZ     200000000UL
#endif

#ifdef CONFIG_RK3588_SPI0
#  if !defined(PIN_SPI0_CLK) || !defined(PIN_SPI0_MOSI) || \
      !defined(PIN_SPI0_MISO)
#    error "CONFIG_RK3588_SPI0 requires PIN_SPI0_CLK/MOSI/MISO in board.h"
#  endif
#  if (RK3588_PIN_PERIPH(PIN_SPI0_CLK)  != RK3588_PERIPH_SPI0) || \
      (RK3588_PIN_PERIPH(PIN_SPI0_MOSI) != RK3588_PERIPH_SPI0) || \
      (RK3588_PIN_PERIPH(PIN_SPI0_MISO) != RK3588_PERIPH_SPI0)
#    error "PIN_SPI0_* must select valid SPI0 pins in pinmap.h"
#  endif
#endif

#ifdef CONFIG_RK3588_SPI1
#  if !defined(PIN_SPI1_CLK) || !defined(PIN_SPI1_MOSI) || \
      !defined(PIN_SPI1_MISO)
#    error "CONFIG_RK3588_SPI1 requires PIN_SPI1_CLK/MOSI/MISO in board.h"
#  endif
#  if (RK3588_PIN_PERIPH(PIN_SPI1_CLK)  != RK3588_PERIPH_SPI1) || \
      (RK3588_PIN_PERIPH(PIN_SPI1_MOSI) != RK3588_PERIPH_SPI1) || \
      (RK3588_PIN_PERIPH(PIN_SPI1_MISO) != RK3588_PERIPH_SPI1)
#    error "PIN_SPI1_* must select valid SPI1 pins in pinmap.h"
#  endif
#endif

#ifdef CONFIG_RK3588_SPI2
#  if !defined(PIN_SPI2_CLK) || !defined(PIN_SPI2_MOSI) || \
      !defined(PIN_SPI2_MISO)
#    error "CONFIG_RK3588_SPI2 requires PIN_SPI2_CLK/MOSI/MISO in board.h"
#  endif
#  if (RK3588_PIN_PERIPH(PIN_SPI2_CLK)  != RK3588_PERIPH_SPI2) || \
      (RK3588_PIN_PERIPH(PIN_SPI2_MOSI) != RK3588_PERIPH_SPI2) || \
      (RK3588_PIN_PERIPH(PIN_SPI2_MISO) != RK3588_PERIPH_SPI2)
#    error "PIN_SPI2_* must select valid SPI2 pins in pinmap.h"
#  endif
#endif

#ifdef CONFIG_RK3588_SPI3
#  if !defined(PIN_SPI3_CLK) || !defined(PIN_SPI3_MOSI) || \
      !defined(PIN_SPI3_MISO)
#    error "CONFIG_RK3588_SPI3 requires PIN_SPI3_CLK/MOSI/MISO in board.h"
#  endif
#  if (RK3588_PIN_PERIPH(PIN_SPI3_CLK)  != RK3588_PERIPH_SPI3) || \
      (RK3588_PIN_PERIPH(PIN_SPI3_MOSI) != RK3588_PERIPH_SPI3) || \
      (RK3588_PIN_PERIPH(PIN_SPI3_MISO) != RK3588_PERIPH_SPI3)
#    error "PIN_SPI3_* must select valid SPI3 pins in pinmap.h"
#  endif
#endif

#ifdef CONFIG_RK3588_SPI4
#  if !defined(PIN_SPI4_CLK) || !defined(PIN_SPI4_MOSI) || \
      !defined(PIN_SPI4_MISO)
#    error "CONFIG_RK3588_SPI4 requires PIN_SPI4_CLK/MOSI/MISO in board.h"
#  endif
#  if (RK3588_PIN_PERIPH(PIN_SPI4_CLK)  != RK3588_PERIPH_SPI4) || \
      (RK3588_PIN_PERIPH(PIN_SPI4_MOSI) != RK3588_PERIPH_SPI4) || \
      (RK3588_PIN_PERIPH(PIN_SPI4_MISO) != RK3588_PERIPH_SPI4)
#    error "PIN_SPI4_* must select valid SPI4 pins in pinmap.h"
#  endif
#endif

#define RK3588_SPI_POLL_LIMIT        1000000u
#define RK3588_SPI_IRQ_TIMEOUT       MSEC2TICK(100)
#define RK3588_SPI_DEFAULT_FREQ      10000000u

/****************************************************************************
 * Private Types
 ****************************************************************************/

struct rk3588_spidev_s
{
  struct spi_dev_s spidev;
  uintptr_t        base;
  int              irq;
  int              port;
  mutex_t          lock;
  sem_t            done_sem;
  uint32_t         frequency;
  uint32_t         actual;
  uint32_t         baudr;
  uint32_t         cr0;
  uint8_t          nbits;
  uint8_t          mode;
  uint32_t         clk_pin;
  uint32_t         mosi_pin;
  uint32_t         miso_pin;
  bool             initialized;
  CODE void (*select_cb)(FAR struct spi_dev_s *dev, uint32_t devid,
                         bool selected);
  CODE uint8_t (*status_cb)(FAR struct spi_dev_s *dev, uint32_t devid);
};

/****************************************************************************
 * Private Function Prototypes
 ****************************************************************************/

static int      rk3588_spi_lock(FAR struct spi_dev_s *dev, bool lock);
static void     rk3588_spi_select(FAR struct spi_dev_s *dev, uint32_t devid,
                                  bool selected);
static uint32_t rk3588_spi_setfrequency(FAR struct spi_dev_s *dev,
                                        uint32_t frequency);
static void     rk3588_spi_setmode(FAR struct spi_dev_s *dev,
                                   enum spi_mode_e mode);
static void     rk3588_spi_setbits(FAR struct spi_dev_s *dev, int nbits);
static uint8_t  rk3588_spi_status(FAR struct spi_dev_s *dev, uint32_t devid);
static uint32_t rk3588_spi_send(FAR struct spi_dev_s *dev, uint32_t wd);
static void     rk3588_spi_exchange(FAR struct spi_dev_s *dev,
                                    FAR const void *txbuffer,
                                    FAR void *rxbuffer, size_t nwords);
#ifndef CONFIG_SPI_EXCHANGE
static void     rk3588_spi_sndblock(FAR struct spi_dev_s *dev,
                                    FAR const void *txbuffer, size_t nwords);
static void     rk3588_spi_recvblock(FAR struct spi_dev_s *dev,
                                     FAR void *rxbuffer, size_t nwords);
#endif

/****************************************************************************
 * Weak Board Hooks
 ****************************************************************************/

#ifdef CONFIG_RK3588_SPI0
void weak_function rk3588_spi0select(FAR struct spi_dev_s *dev,
                                     uint32_t devid, bool selected)
{
  UNUSED(dev);
  UNUSED(devid);
  UNUSED(selected);
}

uint8_t weak_function rk3588_spi0status(FAR struct spi_dev_s *dev,
                                        uint32_t devid)
{
  UNUSED(dev);
  UNUSED(devid);
  return 0u;
}
#endif

#ifdef CONFIG_RK3588_SPI1
void weak_function rk3588_spi1select(FAR struct spi_dev_s *dev,
                                     uint32_t devid, bool selected)
{
  UNUSED(dev);
  UNUSED(devid);
  UNUSED(selected);
}

uint8_t weak_function rk3588_spi1status(FAR struct spi_dev_s *dev,
                                        uint32_t devid)
{
  UNUSED(dev);
  UNUSED(devid);
  return 0u;
}
#endif

#ifdef CONFIG_RK3588_SPI2
void weak_function rk3588_spi2select(FAR struct spi_dev_s *dev,
                                     uint32_t devid, bool selected)
{
  UNUSED(dev);
  UNUSED(devid);
  UNUSED(selected);
}

uint8_t weak_function rk3588_spi2status(FAR struct spi_dev_s *dev,
                                        uint32_t devid)
{
  UNUSED(dev);
  UNUSED(devid);
  return 0u;
}
#endif

#ifdef CONFIG_RK3588_SPI3
void weak_function rk3588_spi3select(FAR struct spi_dev_s *dev,
                                     uint32_t devid, bool selected)
{
  UNUSED(dev);
  UNUSED(devid);
  UNUSED(selected);
}

uint8_t weak_function rk3588_spi3status(FAR struct spi_dev_s *dev,
                                        uint32_t devid)
{
  UNUSED(dev);
  UNUSED(devid);
  return 0u;
}
#endif

#ifdef CONFIG_RK3588_SPI4
void weak_function rk3588_spi4select(FAR struct spi_dev_s *dev,
                                     uint32_t devid, bool selected)
{
  UNUSED(dev);
  UNUSED(devid);
  UNUSED(selected);
}

uint8_t weak_function rk3588_spi4status(FAR struct spi_dev_s *dev,
                                        uint32_t devid)
{
  UNUSED(dev);
  UNUSED(devid);
  return 0u;
}
#endif

/****************************************************************************
 * Private Data
 ****************************************************************************/

static const struct spi_ops_s g_rk3588_spi_ops =
{
  .lock         = rk3588_spi_lock,
  .select       = rk3588_spi_select,
  .setfrequency = rk3588_spi_setfrequency,
  .setmode      = rk3588_spi_setmode,
  .setbits      = rk3588_spi_setbits,
  .status       = rk3588_spi_status,
  .send         = rk3588_spi_send,
#ifdef CONFIG_SPI_EXCHANGE
  .exchange     = rk3588_spi_exchange,
#else
  .sndblock     = rk3588_spi_sndblock,
  .recvblock    = rk3588_spi_recvblock,
#endif
};

#ifdef CONFIG_RK3588_SPI0
static struct rk3588_spidev_s g_spi0dev =
{
  .spidev    =
    {
      .ops   = &g_rk3588_spi_ops,
    },
  .base      = RK3588_SPI0_BASE,
  .irq       = RK3588_IRQ_SPI0,
  .port      = 0,
  .lock      = NXMUTEX_INITIALIZER,
  .done_sem  = SEM_INITIALIZER(0),
  .nbits     = 8u,
  .mode      = SPIDEV_MODE0,
  .clk_pin   = PIN_SPI0_CLK,
  .mosi_pin  = PIN_SPI0_MOSI,
  .miso_pin  = PIN_SPI0_MISO,
  .select_cb = rk3588_spi0select,
  .status_cb = rk3588_spi0status,
};
#endif

#ifdef CONFIG_RK3588_SPI1
static struct rk3588_spidev_s g_spi1dev =
{
  .spidev    =
    {
      .ops   = &g_rk3588_spi_ops,
    },
  .base      = RK3588_SPI1_BASE,
  .irq       = RK3588_IRQ_SPI1,
  .port      = 1,
  .lock      = NXMUTEX_INITIALIZER,
  .done_sem  = SEM_INITIALIZER(0),
  .nbits     = 8u,
  .mode      = SPIDEV_MODE0,
  .clk_pin   = PIN_SPI1_CLK,
  .mosi_pin  = PIN_SPI1_MOSI,
  .miso_pin  = PIN_SPI1_MISO,
  .select_cb = rk3588_spi1select,
  .status_cb = rk3588_spi1status,
};
#endif

#ifdef CONFIG_RK3588_SPI2
static struct rk3588_spidev_s g_spi2dev =
{
  .spidev    =
    {
      .ops   = &g_rk3588_spi_ops,
    },
  .base      = RK3588_SPI2_BASE,
  .irq       = RK3588_IRQ_SPI2,
  .port      = 2,
  .lock      = NXMUTEX_INITIALIZER,
  .done_sem  = SEM_INITIALIZER(0),
  .nbits     = 8u,
  .mode      = SPIDEV_MODE0,
  .clk_pin   = PIN_SPI2_CLK,
  .mosi_pin  = PIN_SPI2_MOSI,
  .miso_pin  = PIN_SPI2_MISO,
  .select_cb = rk3588_spi2select,
  .status_cb = rk3588_spi2status,
};
#endif

#ifdef CONFIG_RK3588_SPI3
static struct rk3588_spidev_s g_spi3dev =
{
  .spidev    =
    {
      .ops   = &g_rk3588_spi_ops,
    },
  .base      = RK3588_SPI3_BASE,
  .irq       = RK3588_IRQ_SPI3,
  .port      = 3,
  .lock      = NXMUTEX_INITIALIZER,
  .done_sem  = SEM_INITIALIZER(0),
  .nbits     = 8u,
  .mode      = SPIDEV_MODE0,
  .clk_pin   = PIN_SPI3_CLK,
  .mosi_pin  = PIN_SPI3_MOSI,
  .miso_pin  = PIN_SPI3_MISO,
  .select_cb = rk3588_spi3select,
  .status_cb = rk3588_spi3status,
};
#endif

#ifdef CONFIG_RK3588_SPI4
static struct rk3588_spidev_s g_spi4dev =
{
  .spidev    =
    {
      .ops   = &g_rk3588_spi_ops,
    },
  .base      = RK3588_SPI4_BASE,
  .irq       = RK3588_IRQ_SPI4,
  .port      = 4,
  .lock      = NXMUTEX_INITIALIZER,
  .done_sem  = SEM_INITIALIZER(0),
  .nbits     = 8u,
  .mode      = SPIDEV_MODE0,
  .clk_pin   = PIN_SPI4_CLK,
  .mosi_pin  = PIN_SPI4_MOSI,
  .miso_pin  = PIN_SPI4_MISO,
  .select_cb = rk3588_spi4select,
  .status_cb = rk3588_spi4status,
};
#endif

/****************************************************************************
 * Private Functions
 ****************************************************************************/

static uint32_t rk3588_spi_build_cr0(uint8_t mode, uint8_t nbits)
{
  uint32_t cr0 = RK3588_SPI_CR0_CSM_KEEP | RK3588_SPI_CR0_SSD_ONE |
                 RK3588_SPI_CR0_FRF_SPI | RK3588_SPI_CR0_XFM_TR |
                 RK3588_SPI_CR0_OPM_MASTER;

  if (nbits == 16u)
    {
      cr0 |= RK3588_SPI_CR0_DFS_16BIT | RK3588_SPI_CR0_BHT_16BIT |
             RK3588_SPI_CR0_EM_BIG;
    }
  else
    {
      cr0 |= RK3588_SPI_CR0_DFS_8BIT | RK3588_SPI_CR0_BHT_8BIT |
             RK3588_SPI_CR0_EM_BIG;
    }

  switch (mode)
    {
      case SPIDEV_MODE1:
        cr0 |= RK3588_SPI_CR0_SCPH;
        break;

      case SPIDEV_MODE2:
        cr0 |= RK3588_SPI_CR0_SCPOL;
        break;

      case SPIDEV_MODE3:
        cr0 |= RK3588_SPI_CR0_SCPOL | RK3588_SPI_CR0_SCPH;
        break;

      case SPIDEV_MODE0:
      default:
        break;
    }

  return cr0;
}

static int rk3588_spi_isr(int irq, void *context, void *arg)
{
  FAR struct rk3588_spidev_s *priv = (FAR struct rk3588_spidev_s *)arg;

  UNUSED(irq);
  UNUSED(context);

  if (priv != NULL)
    {
      putreg32(0u, priv->base + RK3588_SPI_IMR);
      putreg32(RK3588_SPI_ICR_ALL, priv->base + RK3588_SPI_ICR);
      nxsem_post(&priv->done_sem);
    }

  return OK;
}

static void rk3588_spi_flush_rx(FAR struct rk3588_spidev_s *priv)
{
  uint32_t spins = RK3588_SPI_FIFO_DEPTH * 2u;

  while (((getreg32(priv->base + RK3588_SPI_SR) &
           RK3588_SPI_SR_RF_EMPTY) == 0u) && (spins-- > 0u))
    {
      (void)getreg32(priv->base + RK3588_SPI_RXDR);
    }
}

static void rk3588_spi_wait_idle(FAR struct rk3588_spidev_s *priv)
{
  uint32_t spins = RK3588_SPI_POLL_LIMIT;

  while (((getreg32(priv->base + RK3588_SPI_SR) &
           RK3588_SPI_SR_BUSY) != 0u) && (spins-- > 0u))
    {
    }
}

static int rk3588_spi_lock(FAR struct spi_dev_s *dev, bool lock)
{
  FAR struct rk3588_spidev_s *priv = (FAR struct rk3588_spidev_s *)dev;

  DEBUGASSERT(!up_interrupt_context());
  if (up_interrupt_context())
    {
      return -EPERM;
    }

  return lock ? nxmutex_lock(&priv->lock) : nxmutex_unlock(&priv->lock);
}

static void rk3588_spi_select(FAR struct spi_dev_s *dev, uint32_t devid,
                              bool selected)
{
  FAR struct rk3588_spidev_s *priv = (FAR struct rk3588_spidev_s *)dev;
  const uint32_t cs_idx = SPIDEVID_INDEX(devid);

  if (selected)
    {
      if (priv->select_cb != NULL)
        {
          priv->select_cb(dev, devid, true);
        }

      /* Rockchip SPI shift engine requires at least one SER bit set to
       * generate SCLK.  Native CS0/CS1 use (1 << cs_idx); GPIO-managed or
       * PX4 device-type IDs (cs_idx >= 2) assert SER bit 0 while board
       * select_cb drives the GPIO chip-select line.
       */

      if (cs_idx < 2u)
        {
          putreg32(1u << cs_idx, priv->base + RK3588_SPI_SER);
        }
      else
        {
          putreg32(1u, priv->base + RK3588_SPI_SER);
        }
    }
  else
    {
      rk3588_spi_wait_idle(priv);
      putreg32(0u, priv->base + RK3588_SPI_ENR);
      putreg32(0u, priv->base + RK3588_SPI_SER);

      if (priv->select_cb != NULL)
        {
          priv->select_cb(dev, devid, false);
        }
    }
}

static uint32_t rk3588_spi_setfrequency(FAR struct spi_dev_s *dev,
                                        uint32_t frequency)
{
  FAR struct rk3588_spidev_s *priv = (FAR struct rk3588_spidev_s *)dev;
  const uint32_t src_freq = (uint32_t)RK3588_SPI_SRC_FREQ_HZ;
  uint32_t div;

  if ((frequency == priv->frequency) && (priv->baudr != 0u))
    {
      return priv->actual;
    }

  if (frequency == 0u)
    {
      div = RK3588_SPI_BAUDR_MAX;
    }
  else
    {
      div = (src_freq + frequency - 1u) / frequency;
      if ((div & 1u) != 0u)
        {
          div++;
        }

      if (div < RK3588_SPI_BAUDR_MIN)
        {
          div = RK3588_SPI_BAUDR_MIN;
        }
      else if (div > RK3588_SPI_BAUDR_MAX)
        {
          div = RK3588_SPI_BAUDR_MAX;
        }
    }

  priv->frequency = frequency;
  priv->baudr     = div;
  priv->actual    = src_freq / div;

  putreg32(0u, priv->base + RK3588_SPI_ENR);
  putreg32(div, priv->base + RK3588_SPI_BAUDR);
  return priv->actual;
}

static void rk3588_spi_setmode(FAR struct spi_dev_s *dev,
                               enum spi_mode_e mode)
{
  FAR struct rk3588_spidev_s *priv = (FAR struct rk3588_spidev_s *)dev;

  priv->mode = (uint8_t)mode;
  priv->cr0  = rk3588_spi_build_cr0(priv->mode, priv->nbits);

  putreg32(0u, priv->base + RK3588_SPI_ENR);
  putreg32(priv->cr0, priv->base + RK3588_SPI_CTRLR0);
}

static void rk3588_spi_setbits(FAR struct spi_dev_s *dev, int nbits)
{
  FAR struct rk3588_spidev_s *priv = (FAR struct rk3588_spidev_s *)dev;

  priv->nbits = (nbits == 16) ? 16u : 8u;
  priv->cr0   = rk3588_spi_build_cr0(priv->mode, priv->nbits);

  putreg32(0u, priv->base + RK3588_SPI_ENR);
  putreg32(priv->cr0, priv->base + RK3588_SPI_CTRLR0);
}

static uint8_t rk3588_spi_status(FAR struct spi_dev_s *dev, uint32_t devid)
{
  FAR struct rk3588_spidev_s *priv = (FAR struct rk3588_spidev_s *)dev;

  if (priv->status_cb != NULL)
    {
      return priv->status_cb(dev, devid);
    }

  return 0u;
}

static void rk3588_spi_exchange(FAR struct spi_dev_s *dev,
                                FAR const void *txbuffer,
                                FAR void *rxbuffer, size_t nwords)
{
  FAR struct rk3588_spidev_s *priv = (FAR struct rk3588_spidev_s *)dev;
  const bool in_isr = up_interrupt_context();
  const bool is_16bit = (priv->nbits == 16u);
  FAR const uint8_t *tx8 = (FAR const uint8_t *)txbuffer;
  FAR uint8_t *rx8 = (FAR uint8_t *)rxbuffer;
  FAR const uint16_t *tx16 = (FAR const uint16_t *)txbuffer;
  FAR uint16_t *rx16 = (FAR uint16_t *)rxbuffer;
  size_t offset = 0u;

  if (nwords == 0u)
    {
      return;
    }

  putreg32(0u, priv->base + RK3588_SPI_ENR);
  putreg32(0u, priv->base + RK3588_SPI_IMR);
  putreg32(RK3588_SPI_ICR_ALL, priv->base + RK3588_SPI_ICR);
  putreg32(0u, priv->base + RK3588_SPI_DMACR);
  putreg32(priv->cr0, priv->base + RK3588_SPI_CTRLR0);

  while (offset < nwords)
    {
      const size_t remain = nwords - offset;
      const size_t chunk = (remain > RK3588_SPI_FIFO_DEPTH) ?
                           RK3588_SPI_FIFO_DEPTH : remain;
      size_t i;

      rk3588_spi_flush_rx(priv);
      putreg32((uint32_t)(chunk - 1u), priv->base + RK3588_SPI_RXFTLR);
      putreg32(RK3588_SPI_ICR_ALL, priv->base + RK3588_SPI_ICR);

      if (!in_isr)
        {
          while (nxsem_trywait(&priv->done_sem) == OK)
            {
            }
        }

      putreg32(1u, priv->base + RK3588_SPI_ENR);

      for (i = 0u; i < chunk; i++)
        {
          uint32_t spins = RK3588_SPI_POLL_LIMIT;
          uint32_t word;

          if (is_16bit)
            {
              word = (tx16 != NULL) ? (uint32_t)tx16[offset + i] : 0xffffu;
            }
          else
            {
              word = (tx8 != NULL) ? (uint32_t)tx8[offset + i] : 0xffu;
            }

          while ((getreg32(priv->base + RK3588_SPI_SR) &
                  RK3588_SPI_SR_TF_FULL) != 0u)
            {
              if (--spins == 0u)
                {
                  goto abort;
                }
            }

          putreg32(word, priv->base + RK3588_SPI_TXDR);
        }

      if (!in_isr)
        {
          int ret;

          putreg32(RK3588_SPI_INT_RF_FULL, priv->base + RK3588_SPI_IMR);
          ret = nxsem_tickwait_uninterruptible(&priv->done_sem,
                                               RK3588_SPI_IRQ_TIMEOUT);
          putreg32(0u, priv->base + RK3588_SPI_IMR);
          if (ret < 0)
            {
              goto abort;
            }
        }

      for (i = 0u; i < chunk; i++)
        {
          uint32_t spins = RK3588_SPI_POLL_LIMIT;
          uint32_t word;

          while ((getreg32(priv->base + RK3588_SPI_SR) &
                  RK3588_SPI_SR_RF_EMPTY) != 0u)
            {
              if (--spins == 0u)
                {
                  goto abort;
                }
            }

          word = getreg32(priv->base + RK3588_SPI_RXDR);
          if (is_16bit)
            {
              if (rx16 != NULL)
                {
                  rx16[offset + i] = (uint16_t)word;
                }
            }
          else
            {
              if (rx8 != NULL)
                {
                  rx8[offset + i] = (uint8_t)word;
                }
            }
        }

      rk3588_spi_wait_idle(priv);
      putreg32(0u, priv->base + RK3588_SPI_ENR);
      offset += chunk;
    }

  return;

abort:
  putreg32(0u, priv->base + RK3588_SPI_IMR);
  putreg32(RK3588_SPI_ICR_ALL, priv->base + RK3588_SPI_ICR);
  putreg32(0u, priv->base + RK3588_SPI_ENR);
}

static uint32_t rk3588_spi_send(FAR struct spi_dev_s *dev, uint32_t wd)
{
  FAR struct rk3588_spidev_s *priv = (FAR struct rk3588_spidev_s *)dev;

  if (priv->nbits == 16u)
    {
      uint16_t tx = (uint16_t)wd;
      uint16_t rx = 0u;

      rk3588_spi_exchange(dev, &tx, &rx, 1u);
      return (uint32_t)rx;
    }
  else
    {
      uint8_t tx = (uint8_t)wd;
      uint8_t rx = 0u;

      rk3588_spi_exchange(dev, &tx, &rx, 1u);
      return (uint32_t)rx;
    }
}

#ifndef CONFIG_SPI_EXCHANGE
static void rk3588_spi_sndblock(FAR struct spi_dev_s *dev,
                                FAR const void *txbuffer, size_t nwords)
{
  rk3588_spi_exchange(dev, txbuffer, NULL, nwords);
}

static void rk3588_spi_recvblock(FAR struct spi_dev_s *dev,
                                 FAR void *rxbuffer, size_t nwords)
{
  rk3588_spi_exchange(dev, NULL, rxbuffer, nwords);
}
#endif

/****************************************************************************
 * Public Functions
 ****************************************************************************/

FAR struct spi_dev_s *rk3588_spibus_initialize(int port)
{
  FAR struct rk3588_spidev_s *priv = NULL;

  switch (port)
    {
#ifdef CONFIG_RK3588_SPI0
      case 0:
        priv = &g_spi0dev;
        break;
#endif
#ifdef CONFIG_RK3588_SPI1
      case 1:
        priv = &g_spi1dev;
        break;
#endif
#ifdef CONFIG_RK3588_SPI2
      case 2:
        priv = &g_spi2dev;
        break;
#endif
#ifdef CONFIG_RK3588_SPI3
      case 3:
        priv = &g_spi3dev;
        break;
#endif
#ifdef CONFIG_RK3588_SPI4
      case 4:
        priv = &g_spi4dev;
        break;
#endif
      default:
        return NULL;
    }

  if (!priv->initialized)
    {
      nxmutex_lock(&priv->lock);
      if (!priv->initialized)
        {
          (void)rk3588_configpin(priv->clk_pin);
          (void)rk3588_configpin(priv->mosi_pin);
          (void)rk3588_configpin(priv->miso_pin);

          priv->nbits = 8u;
          priv->mode  = SPIDEV_MODE0;
          priv->cr0   = rk3588_spi_build_cr0(priv->mode, priv->nbits);

          /* Lazy hardware init: FIFO PIO + IRQ ONLY, DMACR strictly 0 */

          putreg32(0u, priv->base + RK3588_SPI_ENR);
          putreg32(0u, priv->base + RK3588_SPI_SER);
          putreg32(0u, priv->base + RK3588_SPI_IMR);
          putreg32(RK3588_SPI_ICR_ALL, priv->base + RK3588_SPI_ICR);
          putreg32(0u, priv->base + RK3588_SPI_DMACR);
          putreg32(priv->cr0, priv->base + RK3588_SPI_CTRLR0);
          putreg32(RK3588_SPI_FIFO_DEPTH / 2u,
                   priv->base + RK3588_SPI_TXFTLR);
          putreg32((RK3588_SPI_FIFO_DEPTH / 2u) - 1u,
                   priv->base + RK3588_SPI_RXFTLR);

          (void)rk3588_spi_setfrequency(&priv->spidev,
                                        RK3588_SPI_DEFAULT_FREQ);

          irq_attach(priv->irq, rk3588_spi_isr, priv);
          up_enable_irq(priv->irq);
          priv->initialized = true;
        }

      nxmutex_unlock(&priv->lock);
    }

  return &priv->spidev;
}

#endif /* CONFIG_RK3588_SPI */
