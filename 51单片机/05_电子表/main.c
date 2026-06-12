#include "os_cfg.h"
#include "LCD1602.h" // 引入 LCD 驱动
#include "DS1302.h"  // 引入 DS1302 驱动

/* ==================================================================== */
/* --- 1. 硬件引脚定义 (仅按键) --- */
/* ==================================================================== */
sbit K1=P3^1; // 对应 KeyNumber=1
sbit K2=P3^0; // 对应 KeyNumber=2
sbit K3=P3^2; // 对应 KeyNumber=3
sbit K4=P3^3; // 对应 KeyNumber=4

/* ==================================================================== */
/* --- 2. 应用程序逻辑 --- */
/* ==================================================================== */

// KeyNum = 0 (无), 1 (K1), 2 (K2), 3 (K3), 4 (K4)
unsigned char KeyNum;
unsigned char MODE;
unsigned char TimeSetSelect;
unsigned char TimeSetFlashFlag;

void TimeShow(void)
{
	DS1302_ReadTime(); // 调用 DS1302 驱动
	LCD_ShowNum(1,1,DS1302_Time[0],2); // 调用 LCD 驱动
	LCD_ShowNum(1,4,DS1302_Time[1],2);
	LCD_ShowNum(1,7,DS1302_Time[2],2);
	LCD_ShowNum(2,1,DS1302_Time[3],2);
	LCD_ShowNum(2,4,DS1302_Time[4],2);
	LCD_ShowNum(2,7,DS1302_Time[5],2);
}

void TimeSet(void)
{
	// 注意: DS1302_Time[] 是从 DS1302.h extern 来的
	if(KeyNum==2)
	{
		TimeSetSelect++; TimeSetSelect%=6;
	}
	if(KeyNum==3)
	{
		DS1302_Time[TimeSetSelect]++;
		if(DS1302_Time[0]>99){DS1302_Time[0]=0;}
		if(DS1302_Time[1]>12){DS1302_Time[1]=1;}
		if( DS1302_Time[1]==1 || DS1302_Time[1]==3 || DS1302_Time[1]==5 || DS1302_Time[1]==7 || DS1302_Time[1]==8 || DS1302_Time[1]==10 || DS1302_Time[1]==12)
		{ if(DS1302_Time[2]>31){DS1302_Time[2]=1;} }
		else if(DS1302_Time[1]==4 || DS1302_Time[1]==6 || DS1302_Time[1]==9 || DS1302_Time[1]==11)
		{ if(DS1302_Time[2]>30){DS1302_Time[2]=1;} }
		else if(DS1302_Time[1]==2)
		{ if(DS1302_Time[0]%4==0) { if(DS1302_Time[2]>29){DS1302_Time[2]=1;} }
		  else { if(DS1302_Time[2]>28){DS1302_Time[2]=1;} }
		}
		if(DS1302_Time[3]>23){DS1302_Time[3]=0;}
		if(DS1302_Time[4]>59){DS1302_Time[4]=0;}
		if(DS1302_Time[5]>59){DS1302_Time[5]=0;}
	}
	if(KeyNum==4)
	{
		DS1302_Time[TimeSetSelect]--;
		if(DS1302_Time[0]<0){DS1302_Time[0]=99;}
		if(DS1302_Time[1]<1){DS1302_Time[1]=12;}
		if( DS1302_Time[1]==1 || DS1302_Time[1]==3 || DS1302_Time[1]==5 || DS1302_Time[1]==7 || DS1302_Time[1]==8 || DS1302_Time[1]==10 || DS1302_Time[1]==12)
		{ if(DS1302_Time[2]<1){DS1302_Time[2]=31;} if(DS1302_Time[2]>31){DS1302_Time[2]=1;} }
		else if(DS1302_Time[1]==4 || DS1302_Time[1]==6 || DS1302_Time[1]==9 || DS1302_Time[1]==11)
		{ if(DS1302_Time[2]<1){DS1302_Time[2]=30;} if(DS1302_Time[2]>30){DS1302_Time[2]=1;} }
		else if(DS1302_Time[1]==2)
		{ if(DS1302_Time[0]%4==0) { if(DS1302_Time[2]<1){DS1302_Time[2]=29;} if(DS1302_Time[2]>29){DS1302_Time[2]=1;} }
		  else { if(DS1302_Time[2]<1){DS1302_Time[2]=28;} if(DS1302_Time[2]>28){DS1302_Time[2]=1;} }
		}
		if(DS1302_Time[3]<0){DS1302_Time[3]=23;}
		if(DS1302_Time[4]<0){DS1302_Time[4]=59;}
		if(DS1302_Time[5]<0){DS1302_Time[5]=59;}
	}
	
	// 闪烁显示逻辑
	if(TimeSetSelect==0 && TimeSetFlashFlag==1){LCD_ShowString(1,1,"  ");} else {LCD_ShowNum(1,1,DS1302_Time[0],2);}
	if(TimeSetSelect==1 && TimeSetFlashFlag==1){LCD_ShowString(1,4,"  ");} else {LCD_ShowNum(1,4,DS1302_Time[1],2);}
	if(TimeSetSelect==2 && TimeSetFlashFlag==1){LCD_ShowString(1,7,"  ");} else {LCD_ShowNum(1,7,DS1302_Time[2],2);}
	if(TimeSetSelect==3 && TimeSetFlashFlag==1){LCD_ShowString(2,1,"  ");} else {LCD_ShowNum(2,1,DS1302_Time[3],2);}
	if(TimeSetSelect==4 && TimeSetFlashFlag==1){LCD_ShowString(2,4,"  ");} else {LCD_ShowNum(2,4,DS1302_Time[4],2);}
	if(TimeSetSelect==5 && TimeSetFlashFlag==1){LCD_ShowString(2,7,"  ");} else {LCD_ShowNum(2,7,DS1302_Time[5],2);}
}

/* ==================================================================== */
/* --- 3. 任务调度器 & Main 函数  --- */
/* ==================================================================== */

// --- 任务延时 (ms) ---
#define TASK_DELAY0 20   // 20ms: task_key_scan (高优先级)
#define TASK_DELAY1 100  // 100ms: task_logic_update (中优先级)
#define TASK_DELAY2 500  // 500ms: task_flash_toggle (低优先级)

// --- 从 os_c.c 引入 ---
extern unsigned char task_delay[MAX_TASK];
void os_timer0_init(void);
void run(void (*ptask)());

// --- 任务原型 ---
void task_key_scan(void);
void task_logic_update(void);
void task_flash_toggle(void);

// --- 任务函数指针数组 ---
void (* code task[])() = {
    task_key_scan,
    task_logic_update,
    task_flash_toggle
};

/* --- main主函数  --- */
void main(void)
{
	unsigned char i;	
    
    LCD_Init(); // 调用 LCD 驱动
	DS1302_Init(); // 调用 DS1302 驱动
	LCD_ShowString(1,1,"  -  -  ");
	LCD_ShowString(2,1,"  :  :  ");
	DS1302_SetTime(); // 设置初始时间

	os_timer0_init(); // 启动调度器定时器
	EA = 1;		      // 开总中断
	while(1)
	{
		for(i=0;i<MAX_TASK;i++)
			if (task_delay[i]==0) {run(task[i]); break;}		
	}
}

/* ==================================================================== */
/* --- 4. 任务实现 --- */
/* ==================================================================== */

/* --- 任务0：非阻塞按键扫描 (20ms) --- */
void task_key_scan(void)
{ 
    static unsigned char key_state[4] = {0,0,0,0}; 
    unsigned char k_in[4], i;
    
    k_in[0]=K1; k_in[1]=K2; k_in[2]=K3; k_in[3]=K4;
    
    if(KeyNum == 0) 
    {
        for(i=0; i<4; i++)
        {
            switch(key_state[i])
            {
                case 0: // 空闲
                    if(k_in[i] == 0) { key_state[i] = 1; } // 按下
                    break;
                case 1: // 确认 (消抖)
                    if(k_in[i] == 0) {
                        KeyNum = i + 1; // 输出键码
                        key_state[i] = 2; // 进入"等待释放"
                    } else {
                        key_state[i] = 0; // 抖动，返回空闲
                    }
                    break;
                case 2: // 等待释放
                    if(k_in[i] == 1) { key_state[i] = 0; } // 已释放
                    break;
            }
        }
    }
    
	task_delay[0] = TASK_DELAY0;
}

/* --- 任务1：核心逻辑与显示 (100ms) --- */
void task_logic_update(void)
{
 	if(KeyNum==1)
    {
        if(MODE==0){MODE=1;TimeSetSelect=0;}
        else if(MODE==1){MODE=0;DS1302_SetTime();}
    }
    
    switch(MODE)
    {
        case 0: TimeShow(); break;
        case 1: TimeSet(); break;
    }
    
    KeyNum = 0; 
	task_delay[1] = TASK_DELAY1;
}

/* --- 任务2：闪烁标志位 (500ms) --- */
void task_flash_toggle(void)
{
 	TimeSetFlashFlag = !TimeSetFlashFlag;
	task_delay[2] = TASK_DELAY2;
}