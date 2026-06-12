#ifndef _OS_CFG_H_
#define _OS_CFG_H_

#include "reg51.h"

// === 系统配置 ===
#define TIME_PER_SEC 200 	// 定义任务时钟频率，200Hz (也就是5ms一个节拍)
#define CLOCK 11059200		// 请根据你的开发板晶振修改，A2板子通常是11.0592M或12M
#define MAX_TASK 4			// 修改为4个任务

// === 任务函数声明 ===
extern void Task_Key(void);
extern void Task_Logic(void);
extern void Task_Display(void);
extern void Task_Sensor(void);

// === 核心变量与函数 ===
extern unsigned char task_delay[MAX_TASK];
extern void run(void (*ptask)());
extern void os_timer0_init(void);

#endif