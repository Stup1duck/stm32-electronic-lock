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
#include "stm32f4xx_hal.h"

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

void HAL_TIM_MspPostInit(TIM_HandleTypeDef *htim);

/* Exported functions prototypes ---------------------------------------------*/
void Error_Handler(void);

/* USER CODE BEGIN EFP */

/* USER CODE END EFP */

/* Private defines -----------------------------------------------------------*/
#define USER_BTN_Pin GPIO_PIN_0
#define USER_BTN_GPIO_Port GPIOA
#define DISP_RS_Pin GPIO_PIN_7
#define DISP_RS_GPIO_Port GPIOE
#define DISP_RW_Pin GPIO_PIN_10
#define DISP_RW_GPIO_Port GPIOE
#define DISP_ENA_Pin GPIO_PIN_11
#define DISP_ENA_GPIO_Port GPIOE
#define DISP_DB4_Pin GPIO_PIN_12
#define DISP_DB4_GPIO_Port GPIOE
#define DISP_DB5_Pin GPIO_PIN_13
#define DISP_DB5_GPIO_Port GPIOE
#define DISP_DB6_Pin GPIO_PIN_14
#define DISP_DB6_GPIO_Port GPIOE
#define DISP_DB7_Pin GPIO_PIN_15
#define DISP_DB7_GPIO_Port GPIOE
#define KEY_COL0_Pin GPIO_PIN_10
#define KEY_COL0_GPIO_Port GPIOD
#define KEY_COL1_Pin GPIO_PIN_11
#define KEY_COL1_GPIO_Port GPIOD
#define LED1_Pin GPIO_PIN_12
#define LED1_GPIO_Port GPIOD
#define LED2_Pin GPIO_PIN_13
#define LED2_GPIO_Port GPIOD
#define LED3_Pin GPIO_PIN_14
#define LED3_GPIO_Port GPIOD
#define LED4_Pin GPIO_PIN_15
#define LED4_GPIO_Port GPIOD
#define SWT4_Pin GPIO_PIN_6
#define SWT4_GPIO_Port GPIOC
#define SWT5_Pin GPIO_PIN_8
#define SWT5_GPIO_Port GPIOC
#define SWT3_Pin GPIO_PIN_9
#define SWT3_GPIO_Port GPIOC
#define SWT2_Pin GPIO_PIN_15
#define SWT2_GPIO_Port GPIOA
#define SWT1_Pin GPIO_PIN_11
#define SWT1_GPIO_Port GPIOC
#define KEY_COL2_Pin GPIO_PIN_1
#define KEY_COL2_GPIO_Port GPIOD
#define KEY_ROW0_Pin GPIO_PIN_2
#define KEY_ROW0_GPIO_Port GPIOD
#define KEY_ROW1_Pin GPIO_PIN_3
#define KEY_ROW1_GPIO_Port GPIOD
#define KEY_COL3_Pin GPIO_PIN_5
#define KEY_COL3_GPIO_Port GPIOD
#define KEY_ROW2_Pin GPIO_PIN_6
#define KEY_ROW2_GPIO_Port GPIOD
#define KEY_ROW3_Pin GPIO_PIN_7
#define KEY_ROW3_GPIO_Port GPIOD

/* USER CODE BEGIN Private defines */

/* USER CODE END Private defines */

#ifdef __cplusplus
}
#endif

#endif /* __MAIN_H */
