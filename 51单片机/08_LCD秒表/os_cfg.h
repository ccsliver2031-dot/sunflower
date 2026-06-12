#ifndef __OS_CFG_H__
#define __OS_CFG_H__

#include "reg51.h"

#define TIME_PER_SEC 1000 
#define CLOCK 12000000


#define MAX_TASK 3


extern unsigned int task_delay[MAX_TASK];

// º¯ÊýÉùÃ÷
extern void os_timer0_init(void);
extern void run(void (*ptask)());

#endif