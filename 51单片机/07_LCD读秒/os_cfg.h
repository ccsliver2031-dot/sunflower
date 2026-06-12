#ifndef __OS_CFG_H__
#define __OS_CFG_H__


#include "reg51.h"
#define TIME_PER_SEC 1000
#define CLOCK	12000000

#define MAX_TASK 1

extern void task0(void);
extern void task1(void);
extern void task2(void);
extern unsigned char task_delay[MAX_TASK];
extern void run(void (*ptask)());
extern void os_timer0_init(void);

#endif