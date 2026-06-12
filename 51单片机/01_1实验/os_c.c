#include "os_cfg.h"

unsigned char task_delay[MAX_TASK];

// 定时器0初始化
void os_timer0_init(void)
{
 	unsigned char i;
 	for(i=0;i<MAX_TASK;i++) task_delay[i]=0;
 	TMOD = (TMOD & 0XF0) | 0X01; 				// 16Bit定时器模式
	TH0 = (65536-CLOCK/TIME_PER_SEC/12) / 256;	
  	TL0 = (65536-CLOCK/TIME_PER_SEC/12) % 256;      	
 	TR0 = 1; 
	ET0 = 1;									
}

// 系统OS定时中断服务
void os_timer0(void) interrupt 1
{
   	unsigned char i;
	TH0 = (65536-CLOCK/TIME_PER_SEC/12) / 256;	
  	TL0 = (65536-CLOCK/TIME_PER_SEC/12) % 256;      	
  	for(i=0;i<MAX_TASK;i++) if(task_delay[i]) task_delay[i]--;	// 倒计时减1 
} 

void run(void (*ptask)())
{ 
   (*ptask)(); 
}