#include "reg51.h"
#define TIME_PER_SEC 200 	//定义任务时钟频率，200Hz
#define CLOCK 11059200		//定义时钟晶振，单位Hz
#define MAX_TASK 4			//定义任务数量
extern void task0(void);
extern void task1(void);
extern void task2(void);
extern void task3(void);
extern unsigned char task_delay[MAX_TASK];
extern void run(void (*ptask)());
extern void os_timer0_init(void);
