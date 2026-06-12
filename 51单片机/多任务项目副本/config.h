#ifndef __CONFIG_H__
#define __CONFIG_H__

#include <reg52.h> // 包含单片机头文件


sbit K1 = P3^1; // K1键 (模式切换/紧急停止)
sbit K2 = P3^0; // K2键 (参数增加)
sbit K3 = P3^2; // K3键 (启动/设置减少)


#define KEY_DEBOUNCE_TIME   20   // 20ms 消抖
#define KEY_START_TIME      200  // K3 待机启动计时 (0.2s)
#define KEY_LONG_PRESS_TIME 400  // 触发K1模式切换 / K2/K3设置连发 (0.4s)
#define KEY_REPEAT_RATE     80   // K2/K3 连发速率 (0.08s)

//========================================================================
// 3. EEPROM 地址
//========================================================================
#define EEPROM_ADDR 0x0400 

#endif