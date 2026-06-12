	#include "os_cfg.h"

// 全局任务延时数组 (在此处定义)
unsigned char task_delay[MAX_TASK];

//定时器0初始化
void os_timer0_init(void)
{
	unsigned char i;
	for(i=0;i<MAX_TASK;i++) task_delay[i]=0; // 立即执行所有任务
	TMOD = (TMOD & 0XF0) | 0X01; 				//定时器0工作在模式1
    
    // 使用原 "Timer0.c" 中的 1ms@12MHz 精确值
	TL0 = 0x18;		//设置定时初值
 	TH0 = 0xFC;		//设置定时初值
 	
	TR0 = 1;//
	ET0 = 1; //
}

// 系统OS定时中断服务
void os_timer0(void) interrupt 1
{
 	unsigned char i;
    // 重装定时器
	TL0 = 0x18;	//
 	TH0 = 0xFC; //
    
    // 核心：所有任务延时自减
 	for(i=0;i<MAX_TASK;i++) if(task_delay[i]) task_delay[i]--;	
}

// 任务执行函数
void run(void (*ptask)())
{
   (*ptask)();
}