#ifndef __OS_C_H
#define __OS_C_H

#include "main.h" // 引入STM32的HAL库基础头文件

#define MAX_TASK 4 
// STM32 HAL 库的 SysTick 默认是 1ms 中断一次，所以时间基准是 1000Hz
#define TIME_PER_SEC 1000

extern volatile uint32_t task_delay[MAX_TASK];

void os_init(void);
void os_tick(void);
void run(void (*ptask)(void));

#endif