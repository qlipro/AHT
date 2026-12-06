#include "aht20.h"
#include "cmsis_os.h"

#define AHT20_ADDRESS 0x70

/* AHT20 一次转换手册标称 80ms，原来的 75ms 其实偏紧。
 * 这里留到 80ms；配合下面的 busy 位判断，万一没转完就读下一拍，不会算出错值。 */
#define AHT20_MEAS_MS         80u

/* 单次 I2C 传输超时。100kHz 下读 6 字节约 0.6ms，20ms 绰绰有余。
 * 原来用 HAL_MAX_DELAY：总线一旦被拉死，调用它的任务会永久卡住。          */
#define AHT20_I2C_TIMEOUT_MS  20u

/**
  * @brief  毫秒级等待，按"调度器是否在跑"选择等待方式
  * @note   调度器已运行 → osDelay 让出 CPU（按键任务、idle 都能跑，CPU 不再空转）
  *         调度器未启动 → main() 里的首读，只能 HAL_Delay 忙等
  */
static void AHT20_DelayMs(uint32_t ms)
{
  if (osKernelGetState() == osKernelRunning)
  {
    osDelay(pdMS_TO_TICKS(ms));
  }
  else
  {
    HAL_Delay(ms);
  }
}

/**
  * @brief  初始化AHT20
  */
void AHT20_Init()
{
  uint8_t status = 0;

  AHT20_DelayMs(40);

  if (HAL_I2C_Master_Receive(&hi2c1, AHT20_ADDRESS, &status, 1, AHT20_I2C_TIMEOUT_MS) != HAL_OK)
  {
    return;   /* 读不到状态寄存器就先不校准 */
  }

  if ((status & 0x08) == 0x00)
  {
    uint8_t sendBuffer[3] = {0xBE, 0x08, 0x00};
    HAL_I2C_Master_Transmit(&hi2c1, AHT20_ADDRESS, sendBuffer, 3, AHT20_I2C_TIMEOUT_MS);
  }
}

/**
  * @brief  获取温度和湿度
  * @param  Temperature: 存储获取到的温度
  * @param  Humidity: 存储获取到的湿度
  * @note   任何一步失败都直接返回，调用方的值保持不变。
  *         原实现在读失败时会把全 0 当数据，算出 -50℃ / 0%。
  */
void AHT20_Read(float *Temperature, float *Humidity)
{
  uint8_t sendBuffer[3] = {0xAC, 0x33, 0x00};
  uint8_t readBuffer[6] = {0};
  uint32_t data = 0;

  /* 触发一次转换 */
  if (HAL_I2C_Master_Transmit(&hi2c1, AHT20_ADDRESS, sendBuffer, 3, AHT20_I2C_TIMEOUT_MS) != HAL_OK)
  {
    return;
  }

  /* 等转换完成：让出 CPU，而不是 while(HAL_GetTick()) 空转 80ms */
  AHT20_DelayMs(AHT20_MEAS_MS);

  if (HAL_I2C_Master_Receive(&hi2c1, AHT20_ADDRESS, readBuffer, 6, AHT20_I2C_TIMEOUT_MS) != HAL_OK)
  {
    return;
  }

  /* busy 位仍为 1：转换还没完成，本次不更新 */
  if ((readBuffer[0] & 0x80) != 0x00)
  {
    return;
  }

  data = ((uint32_t)readBuffer[3] >> 4) + ((uint32_t)readBuffer[2] << 4) + ((uint32_t)readBuffer[1] << 12);
  *Humidity = data * 100.0f / (1 << 20);

  data = (((uint32_t)readBuffer[3] & 0x0F) << 16) + ((uint32_t)readBuffer[4] << 8) + (uint32_t)readBuffer[5];
  *Temperature = data * 200.0f / (1 << 20) - 50;
}
