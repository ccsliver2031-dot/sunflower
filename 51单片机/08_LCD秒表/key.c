#include "key.h"
#include "os_cfg.h"

sbit K1=P3^1;
sbit K2=P3^0;
sbit K3=P3^2;

#define KEY_STATE_IDLE 0
#define KEY_STATE_DEBOUNCE 1
#define KEY_STATE_WAIT_RELEASE 2

#define KEY_DEBOUNCE_TIME 5

// 全局变量定义 
volatile bit K1_Short_Flag = 0;
volatile bit K2_Short_Flag = 0;
unsigned char SYSMODE = MODE_IDLE;
unsigned int counting = 0;
unsigned int counting_stop = 0; // 内部记忆变量
bit is_counting = 0;

// 模块内部变量
static volatile unsigned char K1_State = KEY_STATE_IDLE;
static volatile unsigned char K2_State = KEY_STATE_IDLE;
static volatile unsigned int K1_Timer = 0;
static volatile unsigned int K2_Timer = 0;

void Logic_Update(void)
{
    // K1: 开始/暂停
	if(SYSMODE==MODE_IDLE && K1_Short_Flag)
	{
		K1_Short_Flag=0;
		is_counting=1;
		SYSMODE=MODE_RUN;
	}
	else if(SYSMODE==MODE_RUN && K1_Short_Flag)
	{
		K1_Short_Flag=0;
		is_counting=0;
		counting_stop=counting;
		 //counting=0; 
		SYSMODE=MODE_STOP;
	}
	else if(SYSMODE==MODE_STOP && K1_Short_Flag)
	{
		K1_Short_Flag=0;
		counting=counting_stop;
		is_counting=1;
		SYSMODE=MODE_RUN;
	}
    
    // K2: 只有暂停时可以复位
	if(SYSMODE==MODE_STOP && K2_Short_Flag)
	{
		K2_Short_Flag=0;
		is_counting=0;
		counting=0;
        counting_stop=0;
		SYSMODE=MODE_IDLE;
	}
    // 防止多余的标志位残留
    K1_Short_Flag = 0;
    K2_Short_Flag = 0;
}

void Key_Scan_Task()
{
		if(SYSMODE == MODE_RUN) // 只有运行时禁止K2
		{
			K2_Short_Flag=0;
			K2_State=KEY_STATE_IDLE;
		}
		
		switch(K1_State)
		{
			case KEY_STATE_IDLE:
				if(K1==0){K1_State=KEY_STATE_DEBOUNCE;K1_Timer=0;}
				break;
			
			case KEY_STATE_DEBOUNCE:
				K1_Timer++;
				if(K1_Timer>=KEY_DEBOUNCE_TIME)
				{
					if(K1==0){K1_State=KEY_STATE_WAIT_RELEASE;K1_Timer=0;}
					else {K1_State=KEY_STATE_IDLE;}
				}
				break;
				
			case KEY_STATE_WAIT_RELEASE:
				K1_Timer++;
				if(K1==1){K1_State=KEY_STATE_IDLE;K1_Short_Flag=1;}
				break;
		}
		
		switch(K2_State)
		{
			case KEY_STATE_IDLE:
				if(K2==0){K2_State=KEY_STATE_DEBOUNCE;K2_Timer=0;}
				break;
			
			case KEY_STATE_DEBOUNCE:
				K2_Timer++;
				if(K2_Timer>=KEY_DEBOUNCE_TIME)
				{
					if(K2==0){K2_State=KEY_STATE_WAIT_RELEASE;K2_Timer=0;}
					else {K2_State=KEY_STATE_IDLE;}
				}
				break;
				
			case KEY_STATE_WAIT_RELEASE:
				K2_Timer++;
				if(K2==1){K2_State=KEY_STATE_IDLE;K2_Short_Flag=1;}
				break;
		}
}