#ifndef __KEY_H__
#define __KEY_H__

#include "reg51.h"

// 定义按键引脚 (根据你的开发板实际连接修改这里)
sbit KEY_MODE = P3^1; // K1: 模式/切换
sbit KEY_ADD  = P3^0; // K2: 加
sbit KEY_DEC  = P3^2; // K3: 减

// 定义系统模式状态
#define MODE_NORMAL      0  // 正常显示
#define MODE_SET_TIME    1  // 设置时间
#define MODE_SET_TEMP    2  // 设置温度报警
#define MODE_SET_CLOCK   3  // 设置闹钟

// 全局变量声明
extern unsigned char System_Mode;     // 当前系统模式 (0-3)
extern unsigned char Edit_Index;      // 当前正在编辑的时间位 (0:年, 1:月, 2:日, 3:时, 4:分, 5:秒)
extern unsigned char Time_Buf[7];     // 读写DS1302的时间缓存数组 [秒,分,时,日,月,周,年]
extern int Alarm_Temp_Limit;          // 温度报警阈值 (放大10倍存储, 例255代表25.5度)
extern unsigned char Alarm_Clock_H;   // 闹钟时
extern unsigned char Alarm_Clock_M;   // 闹钟分

// 函数声明
void Key_Init(void);
void Key_Scan(void); // 此函数放入 Task0 中周期调用

#endif