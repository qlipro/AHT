/*
 * keyb.c
 *
 *  Created on: 2026年4月11日
 *      Author: jt
 */

#include "keyb.h"
#include "i2c.h"

#define keyb_ADDRESS 0x65<<1

/* 原来用 HAL_MAX_DELAY：一旦总线被拉死或正在被刷屏占用，任务会永久卡住。
 * 这里给 20ms 上限，让调用者能"失败→下一拍重试"，而不是挂死。 */
#define KEYB_TIMEOUT_MS  20u

uint8_t keyb_read(uint8_t *data ){
	if( HAL_I2C_Master_Receive(&hi2c1, keyb_ADDRESS, data, 2, KEYB_TIMEOUT_MS)
			== HAL_OK){
		return 1;
	}
		return 0;
}

/* 把读到的两字节位图翻译成字符；无键返回 '\0' */
static char keyb_decode(const uint8_t *temp)
{
    // 无按键按下
    if (temp[0] == 0 && temp[1] == 0) {
        return '\0';
    }

    // 检查 temp[0] 的各位 (第一个字节)
    if (temp[0] & 0x01) return '0';
    if (temp[0] & 0x02) return '8';
    if (temp[0] & 0x04) return '5';
    if (temp[0] & 0x08) return '2';
    if (temp[0] & 0x10) return '#';
    if (temp[0] & 0x20) return '9';
    if (temp[0] & 0x40) return '6';
    if (temp[0] & 0x80) return '3';

    // 检查 temp[1] 的各位 (第二个字节)
    if (temp[1] & 0x01) return 'A';
    if (temp[1] & 0x02) return 'B';
    if (temp[1] & 0x04) return 'C';
    if (temp[1] & 0x08) return 'D';
    if (temp[1] & 0x10) return '1';
    if (temp[1] & 0x20) return '4';
    if (temp[1] & 0x40) return '7';
    if (temp[1] & 0x80) return '*';

    return '\0';
}

char keyb_getKey(void) {
    uint8_t temp[2] = {0};

    // 读取键盘数据
    if (!keyb_read(temp)) {
        return '\0';  // 读取失败
    }

    return keyb_decode(temp);
}

/**
  * @brief  扫描一次键盘，能区分"I2C 失败"和"确实没按键"
  * @param  key: 输出，读到的字符；无键或被传入 NULL 时写 '\0'
  * @retval  1 = 有键按下; 0 = 读成功但无键; -1 = I2C 读失败(总线忙/超时/NACK)
  */
int keyb_scan(char *key)
{
    uint8_t temp[2] = {0};
    char k;

    if (key != NULL) {
        *key = '\0';
    }

    if (!keyb_read(temp)) {
        return -1;              // 状态未知，调用方应保持原状
    }

    k = keyb_decode(temp);

    if (key != NULL) {
        *key = k;
    }

    return (k != '\0') ? 1 : 0;
}
