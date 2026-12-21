/*
 * pn7160_conf.h - STM32F103 port configuration for NXP PN7160
 *
 * Board wiring comes from Netlist_Schematic1_2026-12-09.tel:
 *   PB6 = I2C1_SCL, PB7 = I2C1_SDA
 *   PB10 = VEN, PB11 = IRQ, PB12 = DWL, PB13 = WKUP
 *   7-bit I2C address 0x28 (ADR0/ADR1 pulled low on this board)
 */
#ifndef PN7160_CONF_H
#define PN7160_CONF_H

#ifdef __cplusplus
extern "C" {
#endif

#include "stm32f1xx_hal.h"

/* I2C interface */
#define PN7160_I2C                      I2C1
#define PN7160_I2C_SCL_GPIO_PORT        GPIOB
#define PN7160_I2C_SCL_GPIO_PIN         GPIO_PIN_6
#define PN7160_I2C_SDA_GPIO_PORT        GPIOB
#define PN7160_I2C_SDA_GPIO_PIN         GPIO_PIN_7

/* 7-bit slave address is 0x28; STM32 HAL expects the 8-bit shifted address. */
#define PN7160_I2C_ADDR_7BIT            0x28U
#define PN7160_I2C_ADDR                 (PN7160_I2C_ADDR_7BIT << 1)
#define PN7160_I2C_CLOCK_SPEED          100000U
#define PN7160_I2C_TIMEOUT_MS           100U

/* Control pins */
#define PN7160_RST_GPIO_PORT            GPIOB   /* VEN */
#define PN7160_RST_GPIO_PIN             GPIO_PIN_10
#define PN7160_IRQ_GPIO_PORT            GPIOB
#define PN7160_IRQ_GPIO_PIN             GPIO_PIN_11
#define PN7160_DWL_GPIO_PORT            GPIOB
#define PN7160_DWL_GPIO_PIN             GPIO_PIN_12
#define PN7160_WKUP_GPIO_PORT           GPIOB
#define PN7160_WKUP_GPIO_PIN            GPIO_PIN_13

#define PN7160_INFINITE_TIMEOUT_MS      0U

/* hi2c1 is created and initialized in main.c (MX_I2C1_Init). The PN7160
 * control pins VEN/IRQ/DWL/WKUP are configured by CubeMX in MX_GPIO_Init. */

#ifdef __cplusplus
}
#endif

#endif /* PN7160_CONF_H */
