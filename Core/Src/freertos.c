/* USER CODE BEGIN Header */
/**
  ******************************************************************************
  * File Name          : freertos.c
  * Description        : Code for freertos applications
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
#include "FreeRTOS.h"
#include "task.h"
#include "main.h"
#include "cmsis_os.h"

/* Private includes ----------------------------------------------------------*/
/* USER CODE BEGIN Includes */
#include "oled.h"
#include "aht20.h"
#include "keyb.h"
#include "stdio.h"
#include "string.h"
#include "i2c.h"
#include "usart.h"
#include "gpio.h"
#include "math.h"
#include <stdbool.h>
/* USER CODE END Includes */

/* Private typedef -----------------------------------------------------------*/
/* USER CODE BEGIN PTD */

/* USER CODE END PTD */

/* Private define ------------------------------------------------------------*/
/* USER CODE BEGIN PD */

/* ---- 最底行（按键行）布局 ----
 * afont16x8：字宽 8px、字高 16px。起点 y=48 时正好占页 6/7，
 * 16 个字 × 8px = 128px，刚好铺满整行。
 * 该行之上：页 0/1 = 串口调试窗(0~15 行)，页 2/3 = 温度(16 行)，
 * 页 4/5 = 湿度(32 行)，互不重叠。                                        */
#define KEYROW_Y        48u
#define KEYROW_COLS     16u

/* 抢占演示开关：
 *   1 = 采集任务每周期无条件整帧刷屏(画"记录")，按键任务自己也刷屏(画"按下")，
 *       两个写者抢同一行的页 6/7 → 能看到闪屏、半行撕裂。
 *       用于"改之前"的对比演示。
 *   0 = 单一显示者：全工程只有采集任务刷屏。正常使用保持 0。                */
#define KEYROW_DEMO     0


/* USER CODE END PD */

/* Private macro -------------------------------------------------------------*/
/* USER CODE BEGIN PM */

/* USER CODE END PM */

/* Private variables ---------------------------------------------------------*/
/* USER CODE BEGIN Variables */
osMutexId_t OLEDMutexHandle;
osMutexId_t I2CMutexHandle;

/* 显存脏标记：任何任务/驱动只允许"改显存 + 置 1"，
 * 只有 StartSensorTask 会清 0 并真正发 I2C 刷屏。
 * 这样 I2C 上永远只有一个刷屏者，"谁在刷屏"这个问题从结构上消失。        */
volatile uint8_t g_oled_dirty = 1;

/* 按键状态与记录 */
static char    s_hist[KEYROW_COLS];   /* 按键记录，左对齐累积            */
static uint8_t s_hist_len;            /* 已记录个数，0..KEYROW_COLS      */
static char    s_key_now;             /* 当前按下的键，'\0' 表示没按      */
static bool    s_key_pressed;         /* 是否处于按下状态                */

/* USER CODE END Variables */
/* Definitions for SensorTask */
osThreadId_t SensorTaskHandle;
const osThreadAttr_t SensorTask_attributes = {
  .name = "SensorTask",
  .stack_size = 512 * 4,
  .priority = (osPriority_t) osPriorityNormal,
};
/* Definitions for KeyTask */
osThreadId_t KeyTaskHandle;
const osThreadAttr_t KeyTask_attributes = {
  .name = "KeyTask",
  .stack_size = 512 * 4,
  .priority = (osPriority_t) osPriorityAboveNormal,
};

/* Private function prototypes -----------------------------------------------*/
/* USER CODE BEGIN FunctionPrototypes */
static void KeyRow_Push(char k);      /* 记录一次按键（仅在按下边沿调用） */
static void KeyRow_Compose(char *line);  /* 按当前状态合成 16 个字符      */
static void KeyRow_Render(void);      /* 只写显存，不发 I2C              */
/* USER CODE END FunctionPrototypes */

void StartSensorTask(void *argument);
void StartKeyTask(void *argument);

void MX_FREERTOS_Init(void); /* (MISRA C 2004 rule 8.1) */

/**
  * @brief  FreeRTOS initialization
  * @param  None
  * @retval None
  */
void MX_FREERTOS_Init(void) {
  /* USER CODE BEGIN Init */

  /* USER CODE END Init */

  /* USER CODE BEGIN RTOS_MUTEX */
  /* add mutexes, ... */

//  osMutexAttr_t OLEDMutex_attr = {
//	.name = "OLEDMutex",
//	.attr_bits = osMutexRecursive | osMutexPrioInherit,  // 使用递归互斥锁
//  };
//  OLEDMutexHandle = osMutexNew(&OLEDMutex_attr);

  /* USER CODE END RTOS_MUTEX */

  /* USER CODE BEGIN RTOS_SEMAPHORES */
  /* add semaphores, ... */
  /* USER CODE END RTOS_SEMAPHORES */

  /* USER CODE BEGIN RTOS_TIMERS */
  /* start timers, add new ones, ... */
  /* USER CODE END RTOS_TIMERS */

  /* USER CODE BEGIN RTOS_QUEUES */
  /* add queues, ... */
  /* USER CODE END RTOS_QUEUES */

  /* Create the thread(s) */
  /* creation of SensorTask */
  SensorTaskHandle = osThreadNew(StartSensorTask, NULL, &SensorTask_attributes);

  /* creation of KeyTask */
  KeyTaskHandle = osThreadNew(StartKeyTask, NULL, &KeyTask_attributes);

  /* USER CODE BEGIN RTOS_THREADS */
  /* add threads, ... */
  /* USER CODE END RTOS_THREADS */

  /* USER CODE BEGIN RTOS_EVENTS */
  /* add events, ... */
  /* USER CODE END RTOS_EVENTS */

}

/* USER CODE BEGIN Header_StartSensorTask */
/**
  * @brief  Function implementing the SensorTask thread.
  * @param  argument: Not used
  * @retval None
  */
/* USER CODE END Header_StartSensorTask */
void StartSensorTask(void *argument)
{
  /* USER CODE BEGIN StartSensorTask */
  float temperature = 0, humidity = 0;
  char message_temp[30];
  char message_hum[30];
  TickType_t last_wake_time = xTaskGetTickCount();
  float shown_temp = -100.0f, shown_hum = -100.0f;   /* 上一次真正上屏的值 */

  /* 首帧：读一次、画一次、刷一次 */
  AHT20_Read(&temperature, &humidity);
  shown_temp = temperature;
  shown_hum  = humidity;

  sprintf(message_temp, "温度: %.1f ℃", temperature);
  sprintf(message_hum,  "湿度: %.1f %%", humidity);
  OLED_PrintString(0, 16, message_temp, &font16x16, OLED_COLOR_NORMAL);
  OLED_PrintString(0, 32, message_hum,  &font16x16, OLED_COLOR_NORMAL);

  KeyRow_Render();
  g_oled_dirty = 0;
  OLED_ShowFrame();

  /* Infinite loop */
  for(;;)
  {
	  AHT20_Read(&temperature, &humidity);

	  if(fabsf(temperature - shown_temp) > 0.1f || fabsf(humidity - shown_hum) > 0.1f)
	  {
		  /* 用本次读到的值，不用上一拍的值 */
		  sprintf(message_temp, "温度: %.1f ℃", temperature);
		  sprintf(message_hum,  "湿度: %.1f %%", humidity);

		  /* printf 只写串口 + 写调试窗显存 + 置脏标记，不再自己刷屏 */
		  printf("temp: %.1f `c,\r\n hum: %.1f %%\r\n", temperature, humidity);

		  OLED_PrintString(0, 16, message_temp, &font16x16, OLED_COLOR_NORMAL);
		  OLED_PrintString(0, 32, message_hum,  &font16x16, OLED_COLOR_NORMAL);

		  shown_temp = temperature;
		  shown_hum  = humidity;
		  g_oled_dirty = 1;
	  }

	  /* 按键行：只改显存，是否上屏交给下面的统一刷屏点 */
	  KeyRow_Render();

#if KEYROW_DEMO
	  /* 演示版：每周期无条件整帧刷新，与按键任务的刷新抢总线、抢同一行 */
	  g_oled_dirty = 0;
	  OLED_ShowFrame();
#else
	  if (g_oled_dirty)
	  {
		  g_oled_dirty = 0;      /* 先清再刷：刷屏期间新置的脏标记不会丢 */
		  OLED_ShowFrame();      /* 全工程唯一的刷屏点 */
	  }
#endif

	  vTaskDelayUntil(&last_wake_time, pdMS_TO_TICKS(100));
  }
  /* USER CODE END StartSensorTask */
}

/* USER CODE BEGIN Header_StartKeyTask */
/**
* @brief Function implementing the KeyTask thread.
* @param argument: Not used
* @retval None
*/
/* USER CODE END Header_StartKeyTask */
void StartKeyTask(void *argument)
{
  /* USER CODE BEGIN StartKeyTask */
  char key = '\0';
  int  rc  = 0;
  TickType_t last_wake_time = xTaskGetTickCount();

  /* Infinite loop */
  for(;;)
  {
	  rc = keyb_scan(&key);

	  if (rc > 0)                     /* 读到按键 */
	  {
		  if (!s_key_pressed || key != s_key_now)
		  {
			  s_key_pressed = true;
			  s_key_now     = key;
			  KeyRow_Push(key);       /* 只在按下边沿记录一次，按住不刷记录 */
			  g_oled_dirty  = 1;
		  }
	  }
	  else if (rc == 0)               /* I2C 读成功，且确实已松开 */
	  {
		  if (s_key_pressed)
		  {
			  s_key_pressed = false;
			  s_key_now     = '\0';
			  g_oled_dirty  = 1;      /* 松开 → 换回"按键记录"画面 */
		  }
	  }
	  /* rc < 0：总线被占或超时，状态未知 → 保持原状，下一拍再试。
	   * 这里刻意不把读失败当成"松开"，否则刷屏期间会误切画面。          */

#if KEYROW_DEMO
	  /* 演示版：本任务自己把"按下"画面画上去并自己刷屏，
	   * 与采集任务的"记录"画面抢同一行(页 6/7) → 出现闪屏与半行撕裂。   */
	  if (g_oled_dirty)
	  {
		  char line[KEYROW_COLS + 1];

		  memset(line, ' ', KEYROW_COLS);
		  if (s_key_pressed)
			  line[0] = s_key_now;
		  else
			  memcpy(line, s_hist, s_hist_len);
		  line[KEYROW_COLS] = '\0';

		  OLED_PrintASCIIString(0, KEYROW_Y, line, &afont16x8, OLED_COLOR_NORMAL);
		  OLED_ShowFrame();
		  g_oled_dirty = 0;
	  }
#endif

	  vTaskDelayUntil(&last_wake_time, pdMS_TO_TICKS(50));
  }
  /* USER CODE END StartKeyTask */
}

/* Private application code --------------------------------------------------*/
/* USER CODE BEGIN Application */

/**
  * @brief  记录一次按键（左对齐累积，满 16 个后整体左移，最早的一个滚出）
  * @param  k: 按下的字符
  */
static void KeyRow_Push(char k)
{
  if (s_hist_len < KEYROW_COLS)
  {
    s_hist[s_hist_len++] = k;
  }
  else
  {
    memmove(s_hist, s_hist + 1, KEYROW_COLS - 1);
    s_hist[KEYROW_COLS - 1] = k;
  }
  g_oled_dirty = 1;
}

/**
  * @brief  按当前状态合成最底行的 16 个字符
  * @param  line: 输出缓冲，长度至少 KEYROW_COLS
  * @note   按下 → 只显示该键，其余补空格；松开 → 显示按键记录
  */
static void KeyRow_Compose(char *line)
{
  memset(line, ' ', KEYROW_COLS);

#if KEYROW_DEMO
  /* 演示版：本函数只画"记录"，"按下"画面由按键任务自己画 → 两个写者。 */
  memcpy(line, s_hist, s_hist_len);
#else
  if (s_key_pressed)
  {
    line[0] = s_key_now;
  }
  else
  {
    memcpy(line, s_hist, s_hist_len);
  }
#endif
}

/**
  * @brief  把最底行画进显存（只操作 GRAM，不发 I2C）
  */
static void KeyRow_Render(void)
{
  char line[KEYROW_COLS + 1];

  /* 只保护"取 16 字节快照"这一步（几微秒），不是保护整帧刷屏。
   * 这样按键任务改记录数组时，不会让本任务读到半新半旧的记录。
   * 刷屏那 100ms 绝不放进临界区——那才是把高优先级任务拖死的做法。      */
  taskENTER_CRITICAL();
  KeyRow_Compose(line);
  taskEXIT_CRITICAL();

  line[KEYROW_COLS] = '\0';
  OLED_PrintASCIIString(0, KEYROW_Y, line, &afont16x8, OLED_COLOR_NORMAL);
}

/* USER CODE END Application */
