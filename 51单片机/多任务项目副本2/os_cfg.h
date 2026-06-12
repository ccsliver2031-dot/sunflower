#ifndef __OS_CFG_H
#define __OS_CFG_H

#include <reg51.h> // 包含标准 8051 寄存器
#include <intrins.h> // 包含 _nop_() 等函数

// 1. 定义最大任务数
//    (task_fast_scan, task_logic_update, task_display_buffer, task_countdown_tick)
#define MAX_TASK 4

// 2. 定义系统节拍频率 (Hz)
//    1000Hz = 1ms/节拍
#define TIME_PER_SEC 1000 

// 3. 定义晶振频率 (Hz)
//    使用 12MHz 晶振，配合 1ms 节拍，定时器重装值为 (65536 - 1000)
//    (12000000 / 12 / 1000 = 1000)
#define CLOCK 12000000UL 

#endif