#include "os_cfg.h"
#include "eeprom.h" 
#include "display.h"
#include "key.h"
/* --- 1. 应用定义 --- */

#define MODE_TIMER 0
#define MODE_SETTINGS 1
#define SETTING_A 0
#define SETTING_B 1

#define TIMER_IDLE 0
#define TIMER_A_HOLD 1
#define TIMER_B_COUNTING 2
#define TIMER_B_PAUSED_A_HOLD 3

#define SEG_A 10
#define SEG_B 11
#define SEG_MINUS 12


/* --- 2. 全局变量 (被其他模块 'extern' 引用) --- */

unsigned int param_a = 2; 
unsigned int param_b = 15; 

unsigned char SysMode = MODE_TIMER;
unsigned char TimerMode = TIMER_IDLE;
unsigned char SettingMode = SETTING_A;
bit isCounting = 0; 

unsigned int Countdown_A_val = 0;
unsigned int Countdown_B_val = 0;
unsigned int Countdown_B_Paused_val = 0; 

volatile bit K1_Short_Flag = 0; 
volatile bit K2_Short_Flag = 0; 
volatile bit K3_Short_Flag = 0; 
volatile bit K1_Long_Flag = 0; 
volatile bit K3_Long_Flag = 0; 
volatile bit K3_Release_Flag = 0;
volatile bit K3_Is_Held = 0; 
volatile bit A_Finished_Flag = 0; 
volatile bit B_Finished_Flag = 0; 


/* --- 3. 核心应用逻辑 --- */


void Logic_Update(void) {
    if (K1_Long_Flag) {
        K1_Long_Flag = 0; 
        if (K3_GetState() != 3 && K3_GetState() != 0) { return; } // 3=HELD, 0=IDLE
        if (SysMode == MODE_TIMER && TimerMode != TIMER_IDLE) { 
            isCounting = 0; Countdown_A_val = 0; Countdown_B_val = 0;
            TimerMode = TIMER_IDLE; 
            return; 
        } 
        else {
            if (SysMode == MODE_TIMER) { SysMode = MODE_SETTINGS; SettingMode = SETTING_A; }
            else { SysMode = MODE_TIMER; EEPROM_SaveParams(param_a, param_b); }
        }
    }
    if (TimerMode == TIMER_B_COUNTING && K3_Short_Flag) {
        K3_Short_Flag = 0; TimerMode = TIMER_B_PAUSED_A_HOLD;
        Countdown_B_Paused_val = Countdown_B_val; Countdown_B_val = 0; 
        Countdown_A_val = param_a * 10; isCounting = 1; 
        return; 
    }
    if (TimerMode == TIMER_B_PAUSED_A_HOLD && K3_Release_Flag) {
        K3_Release_Flag = 0; TimerMode = TIMER_B_COUNTING;
        Countdown_A_val = 0; Countdown_B_val = Countdown_B_Paused_val; 
        isCounting = 1; 
        return;
    }
    if (TimerMode == TIMER_A_HOLD && K3_Release_Flag) {
        K3_Release_Flag = 0; TimerMode = TIMER_IDLE; isCounting = 0; 
        return;
    }
    if (A_Finished_Flag) {
        A_Finished_Flag = 0; TimerMode = TIMER_B_COUNTING;
        Countdown_B_val = param_b * 10; isCounting = 1; 
        return;
    }
    if (B_Finished_Flag) {
        B_Finished_Flag = 0; TimerMode = TIMER_IDLE; 
        return;
    }
    switch (SysMode) {
        case MODE_TIMER:
            if (TimerMode == TIMER_IDLE && K3_Long_Flag) {
                K3_Long_Flag = 0; TimerMode = TIMER_A_HOLD;
                Countdown_A_val = param_a * 10; isCounting = 1; K3_Is_Held = 1;
            }
            break; 
        case MODE_SETTINGS:
            if (K1_Short_Flag) { K1_Short_Flag = 0; SettingMode = (SettingMode == SETTING_A) ? SETTING_B : SETTING_A; }
            if (SettingMode == SETTING_A) {
                if (K2_Short_Flag) { K2_Short_Flag = 0; if (param_a < 99) param_a++; }
                if (K3_Short_Flag) { K3_Short_Flag = 0; if (param_a > 0) param_a--; }
            } else { 
                if (K2_Short_Flag) { K2_Short_Flag = 0; if (param_b < 99) param_b++; }
                if (K3_Short_Flag) { K3_Short_Flag = 0; if (param_b > 0) param_b--; }
            }
            break; 
    }
    K1_Short_Flag = 0; K2_Short_Flag = 0; K3_Short_Flag = 0;
    K3_Long_Flag = 0; K3_Release_Flag = 0; A_Finished_Flag = 0; B_Finished_Flag = 0;
}

void Display_Update(void) {
    unsigned char buf0, buf1, buf2;
    unsigned char dot_mask = 0x00; 
    unsigned char i; 

    switch (SysMode) {
        case MODE_TIMER:
            if (TimerMode == TIMER_A_HOLD || TimerMode == TIMER_B_PAUSED_A_HOLD) {
                buf0 = SEG_A; 
                if (Countdown_A_val >= 100) { 
                    i = Countdown_A_val / 10; 
                    buf1 = i / 10; buf2 = i % 10; 
                } else { 
                    buf1 = Countdown_A_val / 10; buf2 = Countdown_A_val % 10; 
                    dot_mask = 0x02; 
                }
            }
            else if (TimerMode == TIMER_B_COUNTING) {
                buf0 = SEG_B; 
                if (Countdown_B_val >= 100) { 
                    i = Countdown_B_val / 10; 
                    buf1 = i / 10; buf2 = i % 10; 
                } else { 
                    buf1 = Countdown_B_val / 10; buf2 = Countdown_B_val % 10; 
                    dot_mask = 0x02; 
                }
            }
            else { buf0 = SEG_B; buf1 = 0; buf2 = 0; dot_mask = 0x02; }
            break;
            
        case MODE_SETTINGS:
            if (SettingMode == SETTING_A) {
                buf0 = SEG_A;
                if (param_a >= 10) { buf1 = param_a / 10; buf2 = param_a % 10; }
                else { buf1 = param_a; buf2 = 0; dot_mask = 0x02; }
            } else { 
                buf0 = SEG_B;
                if (param_b >= 10) { buf1 = param_b / 10; buf2 = param_b % 10; }
                else { buf1 = param_b; buf2 = 0; dot_mask = 0x02; }
            }
            break;
    }
    
    Display_Set_Buffer(buf0, buf1, buf2, dot_mask);
}


// --- 性能测试专用定义 ---

// 请连接示波器或逻辑分析仪到此引脚
sbit TEST_PIN = P1^0; 

// 性能计数器 (用于调试器观察)
// 如果你的编译器支持，可以在Keil的Watch窗口观察这个数组
volatile unsigned long task_execution_count[MAX_TASK] = {0};	



/* --- 4. 任务调度器 & Main 函数 --- */


#define TASK_DELAY0 1   // 1ms: task_fast_scan (Key+Display)
#define TASK_DELAY1 10  // 10ms: task_logic_update
#define TASK_DELAY2 20  // 20ms: task_display_buffer
#define TASK_DELAY3 100 // 100ms: task_countdown_tick

// --- 从 os_c.c 引入 ---
extern unsigned char task_delay[MAX_TASK];
void os_timer0_init(void);
void run(void (*ptask)());

// --- 任务原型 ---
void task_fast_scan(void);
void task_logic_update(void);
void task_display_buffer(void);
void task_countdown_tick(void);

// --- 任务函数指针数组 ---
void (* code task[])() = {
    task_fast_scan,
    task_logic_update,
    task_display_buffer,
    task_countdown_tick
};

/* --- main主函数 --- */
void main(void)
{
    unsigned char i; 
    EEPROM_LoadParams(&param_a, &param_b); 
    os_timer0_init(); 
    EA = 1; 
    
    // 初始化测试引脚
    TEST_PIN = 0;

    while(1)
    {
        for(i=0; i < MAX_TASK; i++)
        {
            if (task_delay[i] == 0) 
            {
                // --- [性能测量开始] ---
                // 仅测量当前运行的任务，你可以在这里加 if(i==0) 来只测任务0
                TEST_PIN = 1; 
                
                // 执行任务
                run(task[i]); 
                
                // 计数器自增 (用于分析频度)
                task_execution_count[i]++;

                // --- [性能测量结束] ---
                TEST_PIN = 0; 
                
                break; // 这里的 break 决定了这是合作式非抢占调度
            }
        }
    }
}


/* --- 5. 任务实现 --- */


/* --- 任务0：高频扫描任务 (1ms) --- */
/* --- 任务0：高频扫描任务 (1ms) --- */
void task_fast_scan(void)
{
    // 按键扫描 (已优化算法和变量类型)
    Key_Scan_Task(); 
    
    // 数码管扫描 (必须保持高频刷新以防闪烁)
    Display_Scan_Task(); 
    Display_Update_FlashTimer(); 
    
    task_delay[0] = TASK_DELAY0;
}

/* --- 任务1：核心逻辑状态机 (10ms) --- */
void task_logic_update(void)
{
    Logic_Update(); 
    task_delay[1] = TASK_DELAY1;
}

/* --- 任务2：显示缓冲区更新 (20ms) --- */
void task_display_buffer(void)
{
    Display_Update(); 
    task_delay[2] = TASK_DELAY2;
}

/* --- 任务3：倒计时心跳 (100ms) --- */
void task_countdown_tick(void)
{
    if (isCounting) {
        if (Countdown_A_val > 0) {
            Countdown_A_val--;
            if (Countdown_A_val == 0) { 
                isCounting = 0; A_Finished_Flag = 1; 
                // key.c 中的 K3_State 会在 K3_Scan_Task 中
                // 看到 A_Finished_Flag 并自动切换到 KEY_STATE_LONG_HELD
            }
        }
        else if (Countdown_B_val > 0) {
            Countdown_B_val--;
            if (Countdown_B_val == 0) { 
                isCounting = 0; B_Finished_Flag = 1; 
                // K3_State 会在 K3_Scan_Task 中自动恢复 IDLE
            }
        }
    }
    task_delay[3] = TASK_DELAY3;
}