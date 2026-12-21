/**
  ******************************************************************************
  * @file    platform_config.h
  * @brief   Board pin map derived from Netlist_Schematic1_2026-12-09.tel
  *
  * STM32F103CBT6 LQFP48 (U8) netlist pins:
  *   PA0=CLKDIV1, PA1=CLKDIV2, PA2=SAM_IO, PA4=SAM_CLK_SRC
  *   PA5=CMDVCCN, PA6=RSTIN, PA7=EN_5V/3VN
  *   PB0=EN_1.8VN, PB1=OFFN
  *   PB6=I2C1_SCL, PB7=I2C1_SDA, PB10=VEN, PB11=IRQ, PB12=DWL, PB13=WKUP
  *   PA9=UART_TX, PA10=UART_RX
  ******************************************************************************
  */
#ifndef __PLATFORM_CONFIG_H
#define __PLATFORM_CONFIG_H

#ifdef __cplusplus
extern "C" {
#endif

#include "stm32f1xx_hal.h"

/* ==================== USART2 Smartcard (TDA8035) ========================= */
#define SC_USART                     USART2
#define SC_USART_CLK_ENABLE()        __HAL_RCC_USART2_CLK_ENABLE()
#define SC_USART_CLK_DISABLE()       __HAL_RCC_USART2_CLK_DISABLE()
#define SC_USART_FORCE_RESET()       __HAL_RCC_USART2_FORCE_RESET()
#define SC_USART_RELEASE_RESET()     __HAL_RCC_USART2_RELEASE_RESET()

#define SC_TX_GPIO_PORT              GPIOA
#define SC_TX_PIN                    GPIO_PIN_2
#define SC_CK_GPIO_PORT              GPIOA
#define SC_CK_PIN                    GPIO_PIN_4

/* TDA8035 control pins */
#define SC_CMDVCC_GPIO_PORT          GPIOA
#define SC_CMDVCC_PIN                GPIO_PIN_5
#define SC_CMDVCC_CLK_ENABLE()       __HAL_RCC_GPIOA_CLK_ENABLE()

#define SC_RESET_GPIO_PORT           GPIOA
#define SC_RESET_PIN                 GPIO_PIN_6
#define SC_RESET_CLK_ENABLE()        __HAL_RCC_GPIOA_CLK_ENABLE()

#define SC_5V3V_GPIO_PORT            GPIOA
#define SC_5V3V_PIN                  GPIO_PIN_7
#define SC_5V3V_CLK_ENABLE()         __HAL_RCC_GPIOA_CLK_ENABLE()

#define SC_1V8V_GPIO_PORT            GPIOB
#define SC_1V8V_PIN                  GPIO_PIN_0
#define SC_1V8V_CLK_ENABLE()         __HAL_RCC_GPIOB_CLK_ENABLE()

#define SC_CLKDIV1_GPIO_PORT         GPIOA
#define SC_CLKDIV1_PIN               GPIO_PIN_0
#define SC_CLKDIV2_GPIO_PORT         GPIOA
#define SC_CLKDIV2_PIN               GPIO_PIN_1

#define SC_OFF_GPIO_PORT             GPIOB
#define SC_OFF_PIN                   GPIO_PIN_1
#define SC_OFF_CLK_ENABLE()          __HAL_RCC_GPIOB_CLK_ENABLE()
#define SC_OFF_EXTI_IRQn             EXTI1_IRQn

/* ==================== I2C1 (PN7160) ===================================== */
#define NFCC_I2C                      I2C1
#define NFCC_I2C_CLK_ENABLE()         __HAL_RCC_I2C1_CLK_ENABLE()
#define NFCC_I2C_CLK_DISABLE()        __HAL_RCC_I2C1_CLK_DISABLE()
#define NFCC_I2C_SCL_GPIO_PORT        GPIOB
#define NFCC_I2C_SCL_PIN              GPIO_PIN_6
#define NFCC_I2C_SDA_GPIO_PORT        GPIOB
#define NFCC_I2C_SDA_PIN              GPIO_PIN_7

#define NFCC_VEN_GPIO_PORT            GPIOB
#define NFCC_VEN_PIN                  GPIO_PIN_10
#define NFCC_IRQ_GPIO_PORT            GPIOB
#define NFCC_IRQ_PIN                  GPIO_PIN_11
#define NFCC_DWL_GPIO_PORT            GPIOB
#define NFCC_DWL_PIN                  GPIO_PIN_12
#define NFCC_WKUP_GPIO_PORT           GPIOB
#define NFCC_WKUP_PIN                 GPIO_PIN_13

/* 7-bit 0x28; HAL uses the 8-bit shifted address. */
#define NFCC_I2C_ADDR_W              (0x28 << 1)
#define NFCC_I2C_ADDR_R              ((0x28 << 1) | 0x01)

/* ==================== USART1 debug ====================================== */
#define DBG_UART                      USART1
#define DBG_UART_CLK_ENABLE()        __HAL_RCC_USART1_CLK_ENABLE()
#define DBG_UART_TX_GPIO_PORT        GPIOA
#define DBG_UART_TX_PIN              GPIO_PIN_9
#define DBG_UART_RX_GPIO_PORT        GPIOA
#define DBG_UART_RX_PIN              GPIO_PIN_10

#ifdef __cplusplus
}
#endif

#endif /* __PLATFORM_CONFIG_H */
