#include "os_cfg.h"

// 全局任务延时数组 (在此处定义)
unsigned char task_delay[MAX_TASK];

//定时器0初始化
void os_timer0_init(void)
{
	unsigned char i;
	for(i=0;i<MAX_TASK;i++) task_delay[i]=0; // 立即执行所有任务
	TMOD = (TMOD & 0XF0) | 0X01; 				//定时器0工作在模式1，16Bit定时器模式?
    
    // CLOCK 和 TIME_PER_SEC 来自 os_cfg.h
	TH0 = (65536-CLOCK/TIME_PER_SEC/12) / 256;	
	TL0 = (65536-CLOCK/TIME_PER_SEC/12) % 256;
	TR0 =1;
	ET0 =1;									//开启定时器和中断
}

// 系统OS定时中断服务
void os_timer0(void) interrupt 1
{
 	unsigned char i;
    // 重装定时器
	TH0 = (65536-CLOCK/TIME_PER_SEC/12) / 256;	
 	TL0 = (65536-CLOCK/TIME_PER_SEC/12) % 256;	
    
    // 核心：所有任务延时自减
 	for(i=0;i<MAX_TASK;i++) if(task_delay[i]) task_delay[i]--;	
}

// 任务执行函数
void run(void (*ptask)())
{
(*ptask)();
}