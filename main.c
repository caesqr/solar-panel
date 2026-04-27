/* USER CODE BEGIN Header */
/**
  ******************************************************************************
  * @file           : main.c
  * @brief          : Main program body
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
/* Includes ------------------------------------------------------------------*/
#include "main.h"

/* Private includes ----------------------------------------------------------*/
/* USER CODE BEGIN Includes */
#include <stdlib.h>
/* USER CODE END Includes */

/* Private typedef -----------------------------------------------------------*/
/* USER CODE BEGIN PTD */

/* USER CODE END PTD */

/* Private define ------------------------------------------------------------*/
/* USER CODE BEGIN PD */

/* USER CODE END PD */

/* Private macro -------------------------------------------------------------*/
/* USER CODE BEGIN PM */

/* USER CODE END PM */

/* Private variables ---------------------------------------------------------*/
I2C_HandleTypeDef hi2c2;

RTC_HandleTypeDef hrtc;

TIM_HandleTypeDef htim3;

/* USER CODE BEGIN PV */

/* USER CODE END PV */

/* Private function prototypes -----------------------------------------------*/
void SystemClock_Config(void);
static void MX_GPIO_Init(void);
static void MX_I2C2_Init(void);
static void MX_RTC_Init(void);
static void MX_TIM3_Init(void);
/* USER CODE BEGIN PFP */

/* USER CODE END PFP */

/* Private user code ---------------------------------------------------------*/
/* USER CODE BEGIN 0 */

int current(void) { // fetches the current from the INA237
	uint8_t bytes[2];
	HAL_I2C_Mem_Read(&hi2c2, 0x80, 0x7, I2C_MEMADD_SIZE_8BIT, bytes, 2, 100); // read from the INA237's registers. register 0x7 contains the current value. the INA237 has the address 0x40, which is shifted right by 1 bit, as specified in the HAL documentation
	int current = (int)(int8_t)bytes[0] << 8 | (int)bytes[1]; // the current is returned in bytes[2] in the most-significant-byte form, which needs reformatting
	// (HAL I2C protocol) HAL_I2C_Mem_Read function reads the INA237's registers to fetch the signed 16-bit value of the current - p.265 https://www.st.com/resource/en/user_manual/um1850-description-of-stm32f1-hal-and-lowlayer-drivers-stmicroelectronics.pdf
	// (INA237) MSB endianness & current register address & 16-bit register size - p.24 https://www.ti.com/lit/ds/symlink/ina237.pdf
	return current + 32768; // att 2^15 to the current so that it's always a positive integer
}

void azimuth(int direction) { // control azimuth angle with 1, 0 or -1. "1" is tested to be clockwisre and "-1", counterclockwise
	__HAL_TIM_SET_COMPARE(&htim3, TIM_CHANNEL_2, direction ? 15 : 0); // __HAL_TIM_SET_COMPARE function to set the duty cycle of the timer to 15%, meaning the time is at 3.3V 15% of the time, and at 0V for the rest of the time. In STM32CubeMX, the timer is configured to be at 100 hertz - p.522 HAL
	HAL_GPIO_WritePin(GPIOB, GPIO_PIN_0, (direction == 1) ? GPIO_PIN_SET : GPIO_PIN_RESET); // HAL_GPIO_WritePin function to set the pin (3.3V) or to reset it (0V) - p.227 HAL
	HAL_GPIO_WritePin(GPIOB, GPIO_PIN_1, (direction == -1) ? GPIO_PIN_SET : GPIO_PIN_RESET);
}

void altitude(int direction) { // control altitude angle with 1, 0 or -1. "1" is tested to be upwards, and "-1" is downwards. In this case, prolonged "-1" movement makes the panel hit the motor.
    HAL_GPIO_WritePin(GPIOA, GPIO_PIN_5, (direction == 1) ? GPIO_PIN_SET : GPIO_PIN_RESET);
    HAL_GPIO_WritePin(GPIOA, GPIO_PIN_6, (direction == -1) ? GPIO_PIN_SET : GPIO_PIN_RESET);
}

void stop(int seconds) {
	RTC_TimeTypeDef time = {}; // structure for the following funtion - p.395 HAL
	HAL_RTC_GetTime(&hrtc, &time, RTC_FORMAT_BIN); // fetches the running time in the "hours, minutes, seconds" format from the real-time clock - p.401 HAL
	time.Seconds += seconds; // add the desired number of seconds to the time and ensure normal 24:60:60 time format
	time.Minutes += time.Seconds / 60;
	time.Seconds %= 60;
	time.Hours += time.Minutes / 60;
	time.Minutes %= 60;
	time.Hours %= 24;

	RTC_AlarmTypeDef alarm = {.AlarmTime = time, .Alarm = RTC_ALARM_A}; // structure for the following function - p.395 HAL
	HAL_RTC_SetAlarm_IT(&hrtc, &alarm, RTC_FORMAT_BIN); // set the alarm's wake up time for an interrupt - p.403-404 HAL
	__HAL_RTC_ALARM_EXTI_CLEAR_FLAG(); // clear the previous alarm's interrupt, which might be still on, so that the interrupt doesn't fire right away - p.409 HAL
	HAL_PWR_EnterSTOPMode(PWR_LOWPOWERREGULATOR_ON, PWR_STOPENTRY_WFI); // enter the "STOP" low-power mode - p.343, 346 HAL
}

/* USER CODE END 0 */

/**
  * @brief  The application entry point.
  * @retval int
  */
int main(void)
{

  /* USER CODE BEGIN 1 */

  /* USER CODE END 1 */

  /* MCU Configuration--------------------------------------------------------*/

  /* Reset of all peripherals, Initializes the Flash interface and the Systick. */
  HAL_Init();

  /* USER CODE BEGIN Init */

  /* USER CODE END Init */

  /* Configure the system clock */
  SystemClock_Config();

  /* USER CODE BEGIN SysInit */

  /* USER CODE END SysInit */

  /* Initialize all configured peripherals */
  MX_GPIO_Init();
  MX_I2C2_Init();
  MX_RTC_Init();
  MX_TIM3_Init();
  /* USER CODE BEGIN 2 */
  HAL_TIM_PWM_Start(&htim3, TIM_CHANNEL_2); // initiate the timer with the HAL_TIM_PWM_Start function - p.482 HAL
  uint8_t r0[2] = {0x0, 0x10}; // change the current sensing range from 163mV to 40mV (second voltage mode) - p.21 INA237
  uint8_t r1[2] = {0xAB, 0xEC}; // only measure continuous shunt voltage and remove absolute voltage and temperature measurements. Additionally, set each measurement's time to 4092microseconds and add 128 sample historical averaging for extreme precision - p.22-23 INA237
  uint8_t r2[2] = {0xB, 0xB8}; // change ina237 conversion constant to 3000. The maximum current is chosen to be 2A. There is a multiplication factor of 4 since we chose the second voltage mode - formula at p.23 INA237
  HAL_I2C_Mem_Write(&hi2c2, 0x80, 0x0, I2C_MEMADD_SIZE_8BIT, r0, 2, 10); // write the values above to the corresponding registers on the INA237 using the HAL_I2C_Mem_Write function - p.264-265 HAL
  HAL_I2C_Mem_Write(&hi2c2, 0x80, 0x1, I2C_MEMADD_SIZE_8BIT, r1, 2, 10);
  HAL_I2C_Mem_Write(&hi2c2, 0x80, 0x2, I2C_MEMADD_SIZE_8BIT, r2, 2, 10);
  /* USER CODE END 2 */

  /* Infinite loop */
  /* USER CODE BEGIN WHILE */
  int current0 = current();
  int current1;
  int azdir = 1; // keep track of the last azimuth rotation direction
  int aldir = 1; // last altitude direction
  int azreverse = 3;
  int alreverse = 3;
  int ignoretime = 0;
  int ignorecurrent = 10;


  while (1) {
    /* USER CODE END WHILE */

    /* USER CODE BEGIN 3 */
	current1 = current();
	if (current1*100 < current0*98) ignorecurrent -= 1; // decrease ignore current. if the condition holds true 10 times in a row, the algorithm is triggered.
	else ignorecurrent = 10;
	if (ignoretime <= 0 || ignorecurrent <= 0) { // algorithm runs on 2 conditions: if ignoretime is less that 0, or if ignorecurrent is less than 0.
		ignoretime = 600; // re-initiate the conditions. ignoretime is set to 600 seconds, which is ten minutes.
		ignorecurrent = 10;

		while (1) { // do azimuth positioning
			azimuth(azdir);
			HAL_Delay(800); // function to make the MCU wait in milliseconds (still high-power mode) - p.50 HAL
			azimuth(0);
			HAL_Delay(2000);

			if (azreverse <= 0) break; // stop positioning after azimuth changed direction 3 times, on the first run. for subsequent runs, stop after 1 direction change. same thing for altitude
			current1 = current();
			if (100*current1 < current0*99) {

				azdir *= -1;
				azreverse -= 1;
			}
			current0 = current1;
		}
		azreverse = 1;

		while (1) { // do altitude positioning
			altitude(aldir);
			int altime = 2000;
			while (altime > 0) { // check if the microswitch is activated every 100 miliseconds. if it is activated, bring back the panel to a rotation where the microswitch is not activated with altitude(1)
				if (HAL_GPIO_ReadPin(GPIOA, GPIO_PIN_4) == GPIO_PIN_RESET) {
					alreverse -= 1;
					altitude(1);
					while (HAL_GPIO_ReadPin(GPIOA, GPIO_PIN_4) == GPIO_PIN_RESET) HAL_Delay(100);
					HAL_Delay(200);
					break;
				}
				HAL_Delay(100);
				altime -= 100;
			}
			altitude(0);
			HAL_Delay(2000);

			if (alreverse <= 0) break;
			current1 = current();
			if (current1 <= current0) {
				aldir *= -1;
				alreverse -= 1;
			}
			current0 = current1;
		}
		alreverse = 1;
	}

	stop(10); // put MCU in low power mode for 10 seconds.
	ignoretime -= 10; // decrease ignoretime by also 10 seconds. if ignoretime < 0, the algorithm is run
  }
  /* USER CODE END 3 */
}

/**
  * @brief System Clock Configuration
  * @retval None
  */
void SystemClock_Config(void)
{
  RCC_OscInitTypeDef RCC_OscInitStruct = {0};
  RCC_ClkInitTypeDef RCC_ClkInitStruct = {0};
  RCC_PeriphCLKInitTypeDef PeriphClkInit = {0};

  /** Initializes the RCC Oscillators according to the specified parameters
  * in the RCC_OscInitTypeDef structure.
  */
  RCC_OscInitStruct.OscillatorType = RCC_OSCILLATORTYPE_HSI|RCC_OSCILLATORTYPE_LSI;
  RCC_OscInitStruct.HSIState = RCC_HSI_ON;
  RCC_OscInitStruct.HSICalibrationValue = RCC_HSICALIBRATION_DEFAULT;
  RCC_OscInitStruct.LSIState = RCC_LSI_ON;
  RCC_OscInitStruct.PLL.PLLState = RCC_PLL_NONE;
  if (HAL_RCC_OscConfig(&RCC_OscInitStruct) != HAL_OK)
  {
    Error_Handler();
  }

  /** Initializes the CPU, AHB and APB buses clocks
  */
  RCC_ClkInitStruct.ClockType = RCC_CLOCKTYPE_HCLK|RCC_CLOCKTYPE_SYSCLK
                              |RCC_CLOCKTYPE_PCLK1|RCC_CLOCKTYPE_PCLK2;
  RCC_ClkInitStruct.SYSCLKSource = RCC_SYSCLKSOURCE_HSI;
  RCC_ClkInitStruct.AHBCLKDivider = RCC_SYSCLK_DIV1;
  RCC_ClkInitStruct.APB1CLKDivider = RCC_HCLK_DIV1;
  RCC_ClkInitStruct.APB2CLKDivider = RCC_HCLK_DIV1;

  if (HAL_RCC_ClockConfig(&RCC_ClkInitStruct, FLASH_LATENCY_0) != HAL_OK)
  {
    Error_Handler();
  }
  PeriphClkInit.PeriphClockSelection = RCC_PERIPHCLK_RTC;
  PeriphClkInit.RTCClockSelection = RCC_RTCCLKSOURCE_LSI;
  if (HAL_RCCEx_PeriphCLKConfig(&PeriphClkInit) != HAL_OK)
  {
    Error_Handler();
  }
}

/**
  * @brief I2C2 Initialization Function
  * @param None
  * @retval None
  */
static void MX_I2C2_Init(void)
{

  /* USER CODE BEGIN I2C2_Init 0 */

  /* USER CODE END I2C2_Init 0 */

  /* USER CODE BEGIN I2C2_Init 1 */

  /* USER CODE END I2C2_Init 1 */
  hi2c2.Instance = I2C2;
  hi2c2.Init.ClockSpeed = 100000;
  hi2c2.Init.DutyCycle = I2C_DUTYCYCLE_2;
  hi2c2.Init.OwnAddress1 = 128;
  hi2c2.Init.AddressingMode = I2C_ADDRESSINGMODE_7BIT;
  hi2c2.Init.DualAddressMode = I2C_DUALADDRESS_DISABLE;
  hi2c2.Init.OwnAddress2 = 0;
  hi2c2.Init.GeneralCallMode = I2C_GENERALCALL_DISABLE;
  hi2c2.Init.NoStretchMode = I2C_NOSTRETCH_DISABLE;
  if (HAL_I2C_Init(&hi2c2) != HAL_OK)
  {
    Error_Handler();
  }
  /* USER CODE BEGIN I2C2_Init 2 */

  /* USER CODE END I2C2_Init 2 */

}

/**
  * @brief RTC Initialization Function
  * @param None
  * @retval None
  */
static void MX_RTC_Init(void)
{

  /* USER CODE BEGIN RTC_Init 0 */

  /* USER CODE END RTC_Init 0 */

  /* USER CODE BEGIN RTC_Init 1 */

  /* USER CODE END RTC_Init 1 */

  /** Initialize RTC Only
  */
  hrtc.Instance = RTC;
  hrtc.Init.AsynchPrediv = RTC_AUTO_1_SECOND;
  hrtc.Init.OutPut = RTC_OUTPUTSOURCE_ALARM;
  if (HAL_RTC_Init(&hrtc) != HAL_OK)
  {
    Error_Handler();
  }
  /* USER CODE BEGIN RTC_Init 2 */

  /* USER CODE END RTC_Init 2 */

}

/**
  * @brief TIM3 Initialization Function
  * @param None
  * @retval None
  */
static void MX_TIM3_Init(void)
{

  /* USER CODE BEGIN TIM3_Init 0 */

  /* USER CODE END TIM3_Init 0 */

  TIM_MasterConfigTypeDef sMasterConfig = {0};
  TIM_OC_InitTypeDef sConfigOC = {0};

  /* USER CODE BEGIN TIM3_Init 1 */

  /* USER CODE END TIM3_Init 1 */
  htim3.Instance = TIM3;
  htim3.Init.Prescaler = 799;
  htim3.Init.CounterMode = TIM_COUNTERMODE_UP;
  htim3.Init.Period = 100;
  htim3.Init.ClockDivision = TIM_CLOCKDIVISION_DIV1;
  htim3.Init.AutoReloadPreload = TIM_AUTORELOAD_PRELOAD_ENABLE;
  if (HAL_TIM_PWM_Init(&htim3) != HAL_OK)
  {
    Error_Handler();
  }
  sMasterConfig.MasterOutputTrigger = TIM_TRGO_RESET;
  sMasterConfig.MasterSlaveMode = TIM_MASTERSLAVEMODE_DISABLE;
  if (HAL_TIMEx_MasterConfigSynchronization(&htim3, &sMasterConfig) != HAL_OK)
  {
    Error_Handler();
  }
  sConfigOC.OCMode = TIM_OCMODE_PWM1;
  sConfigOC.Pulse = 0;
  sConfigOC.OCPolarity = TIM_OCPOLARITY_HIGH;
  sConfigOC.OCFastMode = TIM_OCFAST_DISABLE;
  if (HAL_TIM_PWM_ConfigChannel(&htim3, &sConfigOC, TIM_CHANNEL_2) != HAL_OK)
  {
    Error_Handler();
  }
  /* USER CODE BEGIN TIM3_Init 2 */

  /* USER CODE END TIM3_Init 2 */
  HAL_TIM_MspPostInit(&htim3);

}

/**
  * @brief GPIO Initialization Function
  * @param None
  * @retval None
  */
static void MX_GPIO_Init(void)
{
  GPIO_InitTypeDef GPIO_InitStruct = {0};
  /* USER CODE BEGIN MX_GPIO_Init_1 */

  /* USER CODE END MX_GPIO_Init_1 */

  /* GPIO Ports Clock Enable */
  __HAL_RCC_GPIOA_CLK_ENABLE();
  __HAL_RCC_GPIOB_CLK_ENABLE();

  /*Configure GPIO pin Output Level */
  HAL_GPIO_WritePin(GPIOA, GPIO_PIN_5|GPIO_PIN_6, GPIO_PIN_RESET);

  /*Configure GPIO pin Output Level */
  HAL_GPIO_WritePin(GPIOB, GPIO_PIN_0|GPIO_PIN_1, GPIO_PIN_RESET);

  /*Configure GPIO pin : PA4 */
  GPIO_InitStruct.Pin = GPIO_PIN_4;
  GPIO_InitStruct.Mode = GPIO_MODE_INPUT;
  GPIO_InitStruct.Pull = GPIO_PULLUP;
  HAL_GPIO_Init(GPIOA, &GPIO_InitStruct);

  /*Configure GPIO pins : PA5 PA6 */
  GPIO_InitStruct.Pin = GPIO_PIN_5|GPIO_PIN_6;
  GPIO_InitStruct.Mode = GPIO_MODE_OUTPUT_PP;
  GPIO_InitStruct.Pull = GPIO_NOPULL;
  GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_LOW;
  HAL_GPIO_Init(GPIOA, &GPIO_InitStruct);

  /*Configure GPIO pins : PB0 PB1 */
  GPIO_InitStruct.Pin = GPIO_PIN_0|GPIO_PIN_1;
  GPIO_InitStruct.Mode = GPIO_MODE_OUTPUT_PP;
  GPIO_InitStruct.Pull = GPIO_NOPULL;
  GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_LOW;
  HAL_GPIO_Init(GPIOB, &GPIO_InitStruct);

  /*Configure GPIO pin : PA11 */
  GPIO_InitStruct.Pin = GPIO_PIN_11;
  GPIO_InitStruct.Mode = GPIO_MODE_AF_PP;
  GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_LOW;
  HAL_GPIO_Init(GPIOA, &GPIO_InitStruct);

  /* USER CODE BEGIN MX_GPIO_Init_2 */

  /* USER CODE END MX_GPIO_Init_2 */
}

/* USER CODE BEGIN 4 */

/* USER CODE END 4 */

/**
  * @brief  This function is executed in case of error occurrence.
  * @retval None
  */
void Error_Handler(void)
{
  /* USER CODE BEGIN Error_Handler_Debug */
  /* User can add his own implementation to report the HAL error return state */
  __disable_irq();
  while (1)
  {
  }
  /* USER CODE END Error_Handler_Debug */
}
#ifdef USE_FULL_ASSERT
/**
  * @brief  Reports the name of the source file and the source line number
  *         where the assert_param error has occurred.
  * @param  file: pointer to the source file name
  * @param  line: assert_param error line source number
  * @retval None
  */
void assert_failed(uint8_t *file, uint32_t line)
{
  /* USER CODE BEGIN 6 */
  /* User can add his own implementation to report the file name and line number,
     ex: printf("Wrong parameters value: file %s on line %d\r\n", file, line) */
  /* USER CODE END 6 */
}
#endif /* USE_FULL_ASSERT */
