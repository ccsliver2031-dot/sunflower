#include "reg51.h"
#define TIMER_PER_SEC 200
#define CLOCK	12000000

#define TASK_MAX 3

extern void task0(void);
extern void task1(void);
extern void task2(void);
extern unsigned char task_delay[MAX_TASK];
extern void run(void (*ptask)());
extern void os_timer0_init(void);