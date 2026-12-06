/* USER CODE BEGIN Header */
/**
  ******************************************************************************
  * @file           : main.c
  * @brief          : Main program body
  ******************************************************************************
  * @attention
  *
  * Copyright (c) 2025 STMicroelectronics.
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
#include "cmsis_os.h"
#include "i2c.h"
#include "usart.h"
#include "gpio.h"

/* Private includes ----------------------------------------------------------*/
/* USER CODE BEGIN Includes */
#include <stdio.h>
#include "string.h"
#include "oled.h"
#include "aht20.h"
#include "keyb.h"

/* 定义在 freertos.c：显存脏标记，1 = 有内容待上屏。
 * _write 只负责"写显存 + 置 1"，不再自己调 OLED_ShowFrame()。            */
extern volatile uint8_t g_oled_dirty;
/* USER CODE END Includes */

/* Private typedef -----------------------------------------------------------*/
/* USER CODE BEGIN PTD */

/* USER CODE END PTD */

/* Private define ------------------------------------------------------------*/
/* USER CODE BEGIN PD */

/* _write() 整块发送串口的超时。
 * 115200 8N1 下 100ms 约能发 1150 字节，一行日志最多几十字节，绰绰有余。
 * 原实现是逐字节发、每字节 300ms：既慢，又会在多任务下被抢占切成碎片。   */
#define WRITE_UART_TIMEOUT_MS   100u

/* USER CODE END PD */

/* Private macro -------------------------------------------------------------*/
/* USER CODE BEGIN PM */

/* USER CODE END PM */

/* Private variables ---------------------------------------------------------*/

/* USER CODE BEGIN PV */
//FILE OLED_stream;
/* USER CODE END PV */

/* Private function prototypes -----------------------------------------------*/
void SystemClock_Config(void);
void MX_FREERTOS_Init(void);
/* USER CODE BEGIN PFP */

/* USER CODE END PFP */

/* Private user code ---------------------------------------------------------*/
/* USER CODE BEGIN 0 */

/*Keil + MicroLIB：printf 直接调用 fputc，无缓冲
 * CubeIDE + GCC：printf 调用 _write，且默认有缓冲，需要刷新或关闭缓冲
 */
int _write(int file, char *ptr, int len){
    UNUSED(file);
	static int x = 0;
	static int y = 0;


    for( int i = 0; i < len; i++){
//    	x=(i*6)% z;y=((i*6)/z)*8;
//    	if(ptr[i] != '\r' ){
//    	OLED_PrintASCIIChar(x, y, ptr[i], &afont8x6, 0);}
//    	if(ptr[i] == '\r' ){z=i*6+6;t=1;}
//    	if(ptr[i] == '\n' ){z=120;t=0;}
//    	if(z != 120 && t == 1 && (i*6)% z == z-12 ){z=120;t=0;}
        if(ptr[i] == '\r'){
            x = 0;  // 回车
        }
        else if(ptr[i] == '\n'){
            x = 0;
            y += 8;  // 换行
            if(y >= 16) y = 0;  // OLED高度限制
        }
        else{
            OLED_PrintASCIIChar(x, y, ptr[i], &afont8x6, 0);
            x += 6;
            if(x >= 120){
                x = 0;
                y += 8;
                if(y >= 16) y = 0;
            }
        }
    }
    g_oled_dirty = 1;   /* 只置脏标记，上屏由 StartSensorTask 统一负责 */

    /* 整块发送：整行只进出一次 HAL_UART_Transmit（一次 __HAL_LOCK）。
     * 逐字节发时，这条任务一旦被抢占，别的任务就可能把字符插进同一行。   */
    HAL_UART_Transmit(&huart2, (uint8_t *)ptr, (uint16_t)len,
                      WRITE_UART_TIMEOUT_MS);

    return len;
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
  MX_I2C1_Init();
  MX_USART2_UART_Init();
  /* USER CODE BEGIN 2 */

  AHT20_Init();
  HAL_Delay(20);
  OLED_Init();

  float temperature, humidity;
  AHT20_Read(&temperature, &humidity);
  printf("temp: %.1f `c,\r\n hum: %.1f %%\r\n", temperature, humidity);

//  HAL_Delay(300);
//  OLED_DrawFilledRectangle(0, 0, 128, 16, 1);
//	OLED_ShowFrame();

//  OLED_PrintASCIIString(0, 0, "\\r", &afont16x8, 0);
//  OLED_ShowFrame();

  /* USER CODE END 2 */

  /* Init scheduler */
  osKernelInitialize();  /* Call init function for freertos objects (in cmsis_os2.c) */
  MX_FREERTOS_Init();

  /* Start scheduler */
  osKernelStart();

  /* We should never get here as control is now taken by the scheduler */

  /* Infinite loop */
  /* USER CODE BEGIN WHILE */
  while (1)
  {
	 //rtos运行中不会进入这个循环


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
  RCC_OscInitStruct.PLL.PLLN = 100;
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

  if (HAL_RCC_ClockConfig(&RCC_ClkInitStruct, FLASH_LATENCY_3) != HAL_OK)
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
