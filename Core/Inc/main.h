/* USER CODE BEGIN Header */
/**
  ******************************************************************************
  * @file           : main.h
  * @brief          : Header for main.c file.
  *                   This file contains the common defines of the application.
  ******************************************************************************
  * @attention
  *
  * Copyright (c) 2026 STMicroelectronics.
  * All rights reserved.
  *
  * This software is licensed under terms that can be found in the LICENSE file
  * in the root directory of this software component.
  * If no LICENSE file comes with this software, it is provided AS-IS.
  *
  ******************************************************************************
  */
/* USER CODE END Header */

/* Define to prevent recursive inclusion -------------------------------------*/
#ifndef __MAIN_H
#define __MAIN_H

#ifdef __cplusplus
extern "C" {
#endif

/* Includes ------------------------------------------------------------------*/
#include "stm32f1xx_hal.h"

/* Private includes ----------------------------------------------------------*/
/* USER CODE BEGIN Includes */

/* USER CODE END Includes */

/* Exported types ------------------------------------------------------------*/
/* USER CODE BEGIN ET */

/* USER CODE END ET */

/* Exported constants --------------------------------------------------------*/
/* USER CODE BEGIN EC */

/* USER CODE END EC */

/* Exported macro ------------------------------------------------------------*/
/* USER CODE BEGIN EM */

/* USER CODE END EM */

/* Exported functions prototypes ---------------------------------------------*/
void Error_Handler(void);

/* USER CODE BEGIN EFP */

/* USER CODE END EFP */

/* Private defines -----------------------------------------------------------*/
#define SAM_CLKDIV1_Pin GPIO_PIN_0
#define SAM_CLKDIV1_GPIO_Port GPIOA
#define SAM_CLKDIV2_Pin GPIO_PIN_1
#define SAM_CLKDIV2_GPIO_Port GPIOA
#define SAM_CMDVCCN_Pin GPIO_PIN_5
#define SAM_CMDVCCN_GPIO_Port GPIOA
#define SAM_RSTIN_Pin GPIO_PIN_6
#define SAM_RSTIN_GPIO_Port GPIOA
#define SAM_EN_5V3VN_Pin GPIO_PIN_7
#define SAM_EN_5V3VN_GPIO_Port GPIOA
#define SAM_EN_1V8VN_Pin GPIO_PIN_0
#define SAM_EN_1V8VN_GPIO_Port GPIOB
#define SAM_OFFN_Pin GPIO_PIN_1
#define SAM_OFFN_GPIO_Port GPIOB
#define SAM_OFFN_EXTI_IRQn EXTI1_IRQn
#define NFCC_VEN_Pin GPIO_PIN_10
#define NFCC_VEN_GPIO_Port GPIOB
#define NFCC_IRQ_Pin GPIO_PIN_11
#define NFCC_IRQ_GPIO_Port GPIOB
#define NFCC_DWL_Pin GPIO_PIN_12
#define NFCC_DWL_GPIO_Port GPIOB
#define NFCC_WKUP_Pin GPIO_PIN_13
#define NFCC_WKUP_GPIO_Port GPIOB
#define USB_VBUS_DET_Pin GPIO_PIN_8
#define USB_VBUS_DET_GPIO_Port GPIOA

/* USER CODE BEGIN Private defines */

/* USER CODE END Private defines */

#ifdef __cplusplus
}
#endif

#endif /* __MAIN_H */
