#ifndef __OS_CFG_H
#define __OS_CFG_H

#include <REGX52.H>
#include <intrins.h> // _nop_()

// 1. 定义最大任务数
// (task_key_scan, task_logic_update, task_flash_toggle)
#define MAX_TASK 3

// 2. 定义系统节拍频率 (Hz)
//    1000Hz = 1ms/节拍 (匹配原 Timer0)
#define TIME_PER_SEC 1000 

// 3. 定义晶振频率 (Hz)
#define CLOCK 12000000UL 

#endif