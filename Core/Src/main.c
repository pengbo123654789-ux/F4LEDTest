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
#include "tim.h"
#include "usart.h"
#include "gpio.h"

/* Private includes ----------------------------------------------------------*/
/* USER CODE BEGIN Includes */
#include <stdio.h>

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

/* USER CODE BEGIN PV */
/* Encoder */
static int32_t  raw_prev       = 0;
static int32_t  pending_delta  = 0;
static uint32_t last_edge      = 0;
static int32_t  enc_count      = 0;
static uint8_t  enc_flash      = 0;
static uint32_t enc_flash_start = 0;

/* Photoelectric sensor (PB4) */
static uint8_t  pb_last        = 1;  /* pulled high, idle = 1 */
static int32_t  pb_count       = 0;
static uint8_t  pb_triggered   = 0;
static uint32_t pb_trigger_time = 0;

/* F10 heartbeat (2s period, 100ms ON) */
static uint32_t hb_timer       = 0;
static uint8_t  hb_on          = 0;
static uint32_t hb_on_start    = 0;

/* USER CODE END PV */

/* Private function prototypes -----------------------------------------------*/
void SystemClock_Config(void);
/* USER CODE BEGIN PFP */

/* USER CODE END PFP */

/* Private user code ---------------------------------------------------------*/
/* USER CODE BEGIN 0 */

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
  MX_TIM2_Init();
  MX_UART4_Init();
  /* USER CODE BEGIN 2 */
  HAL_TIM_Encoder_Start(&htim2, TIM_CHANNEL_ALL);
  raw_prev = (int32_t)__HAL_TIM_GET_COUNTER(&htim2);

  /* PB4: photoelectric sensor input, pull-up, falling edge = active */
  __HAL_RCC_GPIOB_CLK_ENABLE();
  GPIO_InitTypeDef pb4 = {0};
  pb4.Pin  = GPIO_PIN_4;
  pb4.Mode = GPIO_MODE_INPUT;
  pb4.Pull = GPIO_PULLUP;
  HAL_GPIO_Init(GPIOB, &pb4);

  /* Both LEDs OFF (active-low: HIGH = OFF) */
  HAL_GPIO_WritePin(GPIOF, GPIO_PIN_9, GPIO_PIN_SET);
  HAL_GPIO_WritePin(GPIOF, GPIO_PIN_10, GPIO_PIN_SET);
  /* USER CODE END 2 */

  /* Infinite loop */
  /* USER CODE BEGIN WHILE */
  #define ENC_SETTLE_MS    25
  #define ENC_FLASH_MS     80
  #define ENC_COUNT_MAX    20
  #define PB_TRIGGER_CNT   5
  #define PB_ON_MS         1000
  #define HB_PERIOD_MS     2000
  #define HB_ON_MS         100

  while (1)
  {
    uint32_t now = HAL_GetTick();

    /* ============================================= */
    /* 1. Encoder (TIM2, PA0/PA1)                    */
    /* ============================================= */
    int32_t raw_curr  = (int32_t)__HAL_TIM_GET_COUNTER(&htim2);
    int32_t raw_delta = raw_curr - raw_prev;
    raw_prev = raw_curr;

    if (raw_delta != 0)
    {
      pending_delta += raw_delta;
      last_edge      = now;
    }

    if (pending_delta != 0 && (now - last_edge >= ENC_SETTLE_MS))
    {
      if (pending_delta > 0)
      {
        enc_count += pending_delta;
        while (enc_count > ENC_COUNT_MAX)
          enc_count -= (ENC_COUNT_MAX + 1);

        char buf[32];
        int  len = sprintf(buf, "ENC=%ld\r\n", (long)enc_count);
        HAL_UART_Transmit(&huart4, (uint8_t *)buf, len, 100);

        enc_flash       = 1;
        enc_flash_start = now;
      }
      pending_delta = 0;
    }

    /* ============================================= */
    /* 2. Photoelectric sensor (PB4, falling edge)   */
    /* ============================================= */
    uint8_t pb = HAL_GPIO_ReadPin(GPIOB, GPIO_PIN_4);
    if (pb_last == 1 && pb == 0)  /* falling edge */
    {
      pb_count++;
      {
        char buf[24];
        int  len = sprintf(buf, "PB=%ld\r\n", (long)pb_count);
        HAL_UART_Transmit(&huart4, (uint8_t *)buf, len, 100);
      }
      if (pb_count > PB_TRIGGER_CNT)
      {
        pb_triggered    = 1;
        pb_trigger_time = now;
        pb_count        = 0;
      }
    }
    pb_last = pb;

    /* ============================================= */
    /* 3. F9 LED (shared: encoder flash / PB trigger)*/
    /*    PB trigger (1s) takes priority             */
    /* ============================================= */
    if (pb_triggered && (now - pb_trigger_time < PB_ON_MS))
    {
      HAL_GPIO_WritePin(GPIOF, GPIO_PIN_9, GPIO_PIN_RESET);
    }
    else if (pb_triggered)
    {
      pb_triggered = 0;
      HAL_GPIO_WritePin(GPIOF, GPIO_PIN_9, GPIO_PIN_SET);
    }
    else if (enc_flash && (now - enc_flash_start < ENC_FLASH_MS))
    {
      HAL_GPIO_WritePin(GPIOF, GPIO_PIN_9, GPIO_PIN_RESET);
    }
    else
    {
      enc_flash = 0;
      HAL_GPIO_WritePin(GPIOF, GPIO_PIN_9, GPIO_PIN_SET);
    }

    /* ============================================= */
    /* 4. F10 heartbeat (100ms ON every 2s)          */
    /* ============================================= */
    if (now - hb_timer >= HB_PERIOD_MS)
    {
      HAL_GPIO_WritePin(GPIOF, GPIO_PIN_10, GPIO_PIN_RESET);
      hb_on       = 1;
      hb_on_start = now;
      hb_timer    = now;
    }
    if (hb_on && (now - hb_on_start >= HB_ON_MS))
    {
      HAL_GPIO_WritePin(GPIOF, GPIO_PIN_10, GPIO_PIN_SET);
      hb_on = 0;
    }

    HAL_Delay(10);
    /* USER CODE END WHILE */

    /* USER CODE BEGIN 3 */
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

  /** Configure the main internal regulator output voltage
  */
  __HAL_RCC_PWR_CLK_ENABLE();
  __HAL_PWR_VOLTAGESCALING_CONFIG(PWR_REGULATOR_VOLTAGE_SCALE1);

  /** Initializes the RCC Oscillators according to the specified parameters
  * in the RCC_OscInitTypeDef structure.
  */
  RCC_OscInitStruct.OscillatorType = RCC_OSCILLATORTYPE_HSI;
  RCC_OscInitStruct.HSIState = RCC_HSI_ON;
  RCC_OscInitStruct.HSICalibrationValue = RCC_HSICALIBRATION_DEFAULT;
  RCC_OscInitStruct.PLL.PLLState = RCC_PLL_ON;
  RCC_OscInitStruct.PLL.PLLSource = RCC_PLLSOURCE_HSI;
  RCC_OscInitStruct.PLL.PLLM = 8;
  RCC_OscInitStruct.PLL.PLLN = 72;
  RCC_OscInitStruct.PLL.PLLP = RCC_PLLP_DIV2;
  RCC_OscInitStruct.PLL.PLLQ = 4;
  if (HAL_RCC_OscConfig(&RCC_OscInitStruct) != HAL_OK)
  {
    Error_Handler();
  }

  /** Initializes the CPU, AHB and APB buses clocks
  */
  RCC_ClkInitStruct.ClockType = RCC_CLOCKTYPE_HCLK|RCC_CLOCKTYPE_SYSCLK
                              |RCC_CLOCKTYPE_PCLK1|RCC_CLOCKTYPE_PCLK2;
  RCC_ClkInitStruct.SYSCLKSource = RCC_SYSCLKSOURCE_PLLCLK;
  RCC_ClkInitStruct.AHBCLKDivider = RCC_SYSCLK_DIV1;
  RCC_ClkInitStruct.APB1CLKDivider = RCC_HCLK_DIV2;
  RCC_ClkInitStruct.APB2CLKDivider = RCC_HCLK_DIV1;

  if (HAL_RCC_ClockConfig(&RCC_ClkInitStruct, FLASH_LATENCY_2) != HAL_OK)
  {
    Error_Handler();
  }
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
