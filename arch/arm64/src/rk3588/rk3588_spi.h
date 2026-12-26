/****************************************************************************
 * arch/arm64/src/rk3588/rk3588_spi.h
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

#ifndef __ARCH_ARM64_SRC_RK3588_RK3588_SPI_H
#define __ARCH_ARM64_SRC_RK3588_RK3588_SPI_H

/****************************************************************************
 * Included Files
 ****************************************************************************/

#include <nuttx/config.h>

#include <stdbool.h>
#include <stdint.h>
#include <nuttx/spi/spi.h>

#ifdef CONFIG_RK3588_SPI

/****************************************************************************
 * Pre-processor Definitions
 ****************************************************************************/

/* Rockchip RK3588 SPI (rockchip,rk3066-spi) Master Register Offsets.
 * STRICT HARDWARE RULE: Shared PL330 DMAC is forbidden in Jailhouse inmates.
 * DMACR MUST always remain 0; all transfers use 64-entry hardware FIFOs with
 * PIO + GIC SPI interrupts.
 */

#define RK3588_SPI_CTRLR0          0x0000u  /* Control Register 0 */
#define RK3588_SPI_CTRLR1          0x0004u  /* Control Register 1 */
#define RK3588_SPI_ENR             0x0008u  /* SPI Enable */
#define RK3588_SPI_SER             0x000cu  /* Slave Enable (CS0/CS1) */
#define RK3588_SPI_BAUDR           0x0010u  /* Clock Divider (even >= 2) */
#define RK3588_SPI_TXFTLR          0x0014u  /* TX FIFO Threshold Level */
#define RK3588_SPI_RXFTLR          0x0018u  /* RX FIFO Threshold Level */
#define RK3588_SPI_TXFLR           0x001cu  /* TX FIFO Level */
#define RK3588_SPI_RXFLR           0x0020u  /* RX FIFO Level */
#define RK3588_SPI_SR              0x0024u  /* Status Register */
#define RK3588_SPI_IPR             0x0028u  /* Interrupt Polarity */
#define RK3588_SPI_IMR             0x002cu  /* Interrupt Mask Register */
#define RK3588_SPI_ISR             0x0030u  /* Interrupt Status Register */
#define RK3588_SPI_RISR            0x0034u  /* Raw Interrupt Status */
#define RK3588_SPI_ICR             0x0038u  /* Interrupt Clear Register */
#define RK3588_SPI_DMACR           0x003cu  /* DMA Control (MUST remain 0) */
#define RK3588_SPI_TXDR            0x0400u  /* TX FIFO Data Register */
#define RK3588_SPI_RXDR            0x0800u  /* RX FIFO Data Register */

#define RK3588_SPI_CR0_DFS_MASK    (0x3u << 0)
#define RK3588_SPI_CR0_DFS_8BIT    (0x1u << 0)  /* 8-bit frame size */
#define RK3588_SPI_CR0_DFS_16BIT   (0x2u << 0)  /* 16-bit frame size */
#define RK3588_SPI_CR0_SCPH        (0x1u << 6)  /* Clock phase (CPHA=1) */
#define RK3588_SPI_CR0_SCPOL       (0x1u << 7)  /* Clock polarity (CPOL=1) */
#define RK3588_SPI_CR0_CSM_KEEP    (0x0u << 8)  /* Hold CS low while SER!=0 */
#define RK3588_SPI_CR0_SSD_ONE     (0x1u << 10) /* 1 SCLK CS-to-clk delay */
#define RK3588_SPI_CR0_EM_LITTLE   (0x0u << 11) /* Little-endian byte order */
#define RK3588_SPI_CR0_EM_BIG      (0x1u << 11) /* Big-endian byte order */
#define RK3588_SPI_CR0_BHT_16BIT   (0x0u << 13) /* 16-bit APB writes */
#define RK3588_SPI_CR0_BHT_8BIT    (0x1u << 13) /* 8-bit APB byte writes */
#define RK3588_SPI_CR0_FRF_SPI     (0x0u << 16) /* Motorola SPI frame */
#define RK3588_SPI_CR0_XFM_TR      (0x0u << 18) /* Full-duplex TX + RX */
#define RK3588_SPI_CR0_OPM_MASTER  (0x0u << 20) /* Master mode */

#define RK3588_SPI_SR_BUSY         (1u << 0)
#define RK3588_SPI_SR_TF_FULL      (1u << 1)
#define RK3588_SPI_SR_TF_EMPTY     (1u << 2)
#define RK3588_SPI_SR_RF_EMPTY     (1u << 3)
#define RK3588_SPI_SR_RF_FULL      (1u << 4)

#define RK3588_SPI_INT_RF_FULL     (1u << 4)
#define RK3588_SPI_ICR_ALL         0x0fu

#define RK3588_SPI_FIFO_DEPTH      64u
#define RK3588_SPI_BAUDR_MIN       2u
#define RK3588_SPI_BAUDR_MAX       65534u

/****************************************************************************
 * Public Function Prototypes
 ****************************************************************************/

#ifndef __ASSEMBLY__

#undef EXTERN
#if defined(__cplusplus)
#define EXTERN extern "C"
extern "C"
{
#else
#define EXTERN extern
#endif

/****************************************************************************
 * Name: rk3588_spibus_initialize
 *
 * Description:
 *   Initialize the selected RK3588 SPI controller (port 0..4) lazily on
 *   first call and return a standard NuttX struct spi_dev_s interface.
 *
 ****************************************************************************/

FAR struct spi_dev_s *rk3588_spibus_initialize(int port);

/* Optional board-specific chip-select and media-status weak hooks */

#ifdef CONFIG_RK3588_SPI0
void rk3588_spi0select(FAR struct spi_dev_s *dev, uint32_t devid,
                       bool selected);
uint8_t rk3588_spi0status(FAR struct spi_dev_s *dev, uint32_t devid);
#endif

#ifdef CONFIG_RK3588_SPI1
void rk3588_spi1select(FAR struct spi_dev_s *dev, uint32_t devid,
                       bool selected);
uint8_t rk3588_spi1status(FAR struct spi_dev_s *dev, uint32_t devid);
#endif

#ifdef CONFIG_RK3588_SPI2
void rk3588_spi2select(FAR struct spi_dev_s *dev, uint32_t devid,
                       bool selected);
uint8_t rk3588_spi2status(FAR struct spi_dev_s *dev, uint32_t devid);
#endif

#ifdef CONFIG_RK3588_SPI3
void rk3588_spi3select(FAR struct spi_dev_s *dev, uint32_t devid,
                       bool selected);
uint8_t rk3588_spi3status(FAR struct spi_dev_s *dev, uint32_t devid);
#endif

#ifdef CONFIG_RK3588_SPI4
void rk3588_spi4select(FAR struct spi_dev_s *dev, uint32_t devid,
                       bool selected);
uint8_t rk3588_spi4status(FAR struct spi_dev_s *dev, uint32_t devid);
#endif

#undef EXTERN
#if defined(__cplusplus)
}
#endif

#endif /* !__ASSEMBLY__ */
#endif /* CONFIG_RK3588_SPI */
#endif /* __ARCH_ARM64_SRC_RK3588_RK3588_SPI_H */
