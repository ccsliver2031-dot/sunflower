#include "main.h"   
#include "key.h"          
#include "display.h"      
#include "timer.h"       
#include "24c02.h"       


// --- 核心参数 ---
unsigned int param_a = 2; // 激活时间
unsigned int param_b = 15; // 计时时间

// --- 全局状态变量 ---
unsigned char SysMode = MODE_TIMER;
unsigned char SettingMode = SETTING_A;
unsigned char TimerMode = TIMER_IDLE;
bit isCounting = 0; 

// --- 倒计时专用变量 ---
unsigned int Countdown_A_val = 0;
unsigned int Countdown_B_val = 0;
unsigned int Countdown_B_Paused_val = 0; 

// --- 按键标志 ---
volatile bit K1_Short_Flag = 0; 
volatile bit K2_Short_Flag = 0; 
volatile bit K3_Short_Flag = 0; 
volatile bit K1_Long_Flag = 0;  
volatile bit K3_Long_Flag = 0;  
volatile bit K3_Release_Flag = 0;
volatile bit K3_Is_Held = 0;      
volatile bit A_Finished_Flag = 0; 
volatile bit B_Finished_Flag = 0; 


void Logic_Update(void);
void Display_Update(void);


void main() {
    EEPROM_LoadParams(&param_a, &param_b); // 1. 上电加载参数
    Init_Timer0();                         // 2. 启动 1ms 定时器

    while(1) {
        Logic_Update();     // 3. 核心逻辑状态机 
        Display_Update();   // 4. 更新显示缓冲区
    }
}



void Logic_Update() {
    
    // --- K1 长按 (模式切换/紧急停止) ---
    if (K1_Long_Flag) {
        K1_Long_Flag = 0; 
        
        if (K3_GetState() != KEY_STATE_IDLE && K3_GetState() != KEY_STATE_LONG_HELD) {
             return; 
        }

        // 1. 优先功能: K1 紧急停止 (仅在计时中)
        if (SysMode == MODE_TIMER && TimerMode != TIMER_IDLE) { 
            isCounting = 0;       
            Countdown_A_val = 0;  
            Countdown_B_val = 0;
            TimerMode = TIMER_IDLE; 
            return; 
        } 
        // 2. K1 模式切换 (在待机或设置中)
        else {
            if (SysMode == MODE_TIMER) {
                SysMode = MODE_SETTINGS;
                SettingMode = SETTING_A; 
            } else {
                SysMode = MODE_TIMER;
                EEPROM_SaveParams(param_a, param_b); 
            }
        }
    }

    // --- K3 计时逻辑 (暂停/恢复/重置) ---

    // 1. K3 在 B 阶段按下 (B_COUNTING -> B_PAUSED)
    if (TimerMode == TIMER_B_COUNTING && K3_Short_Flag) {
        K3_Short_Flag = 0; 
        TimerMode = TIMER_B_PAUSED_A_HOLD;
        Countdown_B_Paused_val = Countdown_B_val; 
        Countdown_B_val = 0; 
        Countdown_A_val = param_a * 10; 
        isCounting = 1; 
        return; 
    }
    
    // 2. K3 在 B 阶段暂停时，松开 (B_PAUSED -> B_COUNTING 恢复)
    if (TimerMode == TIMER_B_PAUSED_A_HOLD && K3_Release_Flag) {
        K3_Release_Flag = 0; 
        TimerMode = TIMER_B_COUNTING;
        Countdown_A_val = 0; 
        Countdown_B_val = Countdown_B_Paused_val; 
        isCounting = 1; 
        return;
    }
    
    // 3. K3 在 A 阶段按住时，松开 (TIMER_A_HOLD -> IDLE 重置)
    if (TimerMode == TIMER_A_HOLD && K3_Release_Flag) {
        K3_Release_Flag = 0; 
        TimerMode = TIMER_IDLE;
        isCounting = 0; 
        return;
    }
    
    // 4. K3 长按到 A 阶段结束 (A_HOLD/B_PAUSED -> B_COUNTING 启动/重置)
    if (A_Finished_Flag) {
        A_Finished_Flag = 0;
        TimerMode = TIMER_B_COUNTING;
        Countdown_B_val = param_b * 10; 
        isCounting = 1; 
        return;
    }
    
    // 5. B 阶段计时结束 (B_COUNTING -> IDLE)
    if (B_Finished_Flag) {
        B_Finished_Flag = 0;
        TimerMode = TIMER_IDLE; 
        return;
    }


    // --- 分模式处理 (状态机自身驱动逻辑) ---
    switch (SysMode) {
        
        case MODE_TIMER:
            switch (TimerMode) {
                
                case TIMER_IDLE: // 待机
                    // K3 长按 (KEY_START_TIME) 启动 A 阶段
                    if (K3_Long_Flag) {
                        K3_Long_Flag = 0; 
                        TimerMode = TIMER_A_HOLD;
                        Countdown_A_val = param_a * 10; 
                        isCounting = 1; 
                        K3_Is_Held = 1; // 修复: 设置 K3 按住标志
                    }
                    break;
            }
            break; 
            
        case MODE_SETTINGS:
            if (K1_Short_Flag) {
                K1_Short_Flag = 0; 
                SettingMode = (SettingMode == SETTING_A) ? SETTING_B : SETTING_A;
            }
            
            if (SettingMode == SETTING_A) {
                if (K2_Short_Flag) { 
                    K2_Short_Flag = 0; 
                    if (param_a < 99) param_a++; 
                }
                if (K3_Short_Flag) { 
                    K3_Short_Flag = 0; 
                    if (param_a > 0) param_a--; 
                }
            } else { 
                if (K2_Short_Flag) { 
                    K2_Short_Flag = 0;
                    if (param_b < 99) param_b++; 
                }
                if (K3_Short_Flag) { 
                    K3_Short_Flag = 0;
                    if (param_b > 0) param_b--; 
                }
            }
            break; 
    }
    
    // --- 清除所有未处理的标志 ---
    K1_Short_Flag = 0; 
    K2_Short_Flag = 0;
    K3_Short_Flag = 0;
    K3_Long_Flag = 0;
    K3_Release_Flag = 0;
    A_Finished_Flag = 0;
    B_Finished_Flag = 0;
}


void Display_Update() {
    unsigned char buf0, buf1, buf2;
    unsigned char dot_mask = 0x00; 

    switch (SysMode) {
        case MODE_TIMER:
            if (TimerMode == TIMER_A_HOLD || TimerMode == TIMER_B_PAUSED_A_HOLD)
            {
                buf0 = SegCode[SEG_A]; 
                if (Countdown_A_val >= 100) { 
                    unsigned char int_part = Countdown_A_val / 10;
                    buf1 = SegCode[int_part / 10]; 
                    buf2 = SegCode[int_part % 10]; 
                } else { 
                    buf1 = SegCode[Countdown_A_val / 10]; 
                    buf2 = SegCode[Countdown_A_val % 10]; 
                    dot_mask = 0x02; 
                }
            }
            else if (TimerMode == TIMER_B_COUNTING)
            {
                buf0 = SegCode[SEG_B]; 
                if (Countdown_B_val >= 100) { 
                    unsigned char int_part = Countdown_B_val / 10;
                    buf1 = SegCode[int_part / 10]; 
                    buf2 = SegCode[int_part % 10]; 
                } else { 
                    buf1 = SegCode[Countdown_B_val / 10]; 
                    buf2 = SegCode[Countdown_B_val % 10]; 
                    dot_mask = 0x02; 
                }
            }
            else 
            {
                buf0 = SegCode[SEG_B];
                buf1 = SegCode[0];
                buf2 = SegCode[0];
                dot_mask = 0x02; // "b0.0"
            }
            break;
            
        case MODE_SETTINGS:
            if (SettingMode == SETTING_A) {
                buf0 = SegCode[SEG_A];
                if (param_a >= 10) { 
                    buf1 = SegCode[param_a / 10];
                    buf2 = SegCode[param_a % 10];
                } else { 
                    buf1 = SegCode[param_a];
                    buf2 = SegCode[0];
                    dot_mask = 0x02; // "aX.0"
                }
            } else { 
                buf0 = SegCode[SEG_B];
                if (param_b >= 10) { 
                    buf1 = SegCode[param_b / 10];
                    buf2 = SegCode[param_b % 10];
                } else { 
                    buf1 = SegCode[param_b];
                    buf2 = SegCode[0];
                    dot_mask = 0x02; // "bX.0"
                }
            }
            break;
    }
    
    Display_Set_Buffer(buf0, buf1, buf2, dot_mask);
}