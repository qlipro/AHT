/*
 * keyb.h
 *
 *  Created on: 2026年4月11日
 *      Author: jt
 */

#ifndef INC_KEYB_H_
#define INC_KEYB_H_

#include "main.h"

uint8_t keyb_read(uint8_t *data );
char keyb_getKey(void) ;

/**
  * @brief  扫描一次键盘，能区分"I2C 失败"和"确实没按键"
  * @param  key: 输出，读到的字符；无键或被传入 NULL 时写 '\0'
  * @retval  1 = 有键按下; 0 = 读成功但无键; -1 = I2C 读失败(总线忙/超时/NACK)
  * @note   与 keyb_getKey 的区别：读失败不再和"松开"混为一谈。
  */
int keyb_scan(char *key);




#endif /* INC_KEYB_H_ */
