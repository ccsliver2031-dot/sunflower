#include "os_cfg.h"
unsigned char task_delay[MAX_TASK];

//定时器0初始化
void os_timer0_init(void)
{
 	unsigned char i;
 	for(i=0;i<MAX_TASK;i++) task_delay[i]=0;
 	TMOD = (TMOD & 0XF0) | 0X01; 				//定时器0工作在模式1，16Bit定时器模式 
	TH0 = (65536-CLOCK/TIME_PER_SEC/12) / 256;	//CRY_OSC,TIME_PER_SEC在easycfg.h中配置
  	TL0 = (65536-CLOCK/TIME_PER_SEC/12) % 256;      	
 	TR0 =1; 
	ET0 =1;									//开启定时器和中断
}

// 系统OS定时中断服务
void os_timer0(void) interrupt 1
{
   	unsigned char i;
	TH0 = (65536-CLOCK/TIME_PER_SEC/12) / 256;	//CRY_OSC,TIME_PER_SEC在easycfg.h中配置
  	TL0 = (65536-CLOCK/TIME_PER_SEC/12) % 256;      	
  	for(i=0;i<MAX_TASK;i++) if(task_delay[i]) task_delay[i]--;	//每节拍对任务延时变量减1 ，减至 0 后，任务就绪。  
} 

void run(void (*ptask)())
{ 
   (*ptask)(); 
}
 
