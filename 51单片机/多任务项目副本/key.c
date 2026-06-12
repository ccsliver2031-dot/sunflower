
#include "main.h"   
#include "config.h" 
#include "key.h"


volatile unsigned char K1_State = KEY_STATE_IDLE;
volatile unsigned char K2_State = KEY_STATE_IDLE;
volatile unsigned char K3_State = KEY_STATE_IDLE;
volatile unsigned long K1_Timer = 0; 
volatile unsigned long K2_Timer = 0; 
volatile unsigned long K3_Timer = 0; 

// --- 按键标志 (定义在 main.c, 此处声明为 "外部" ) ---
extern volatile bit K1_Short_Flag; 
extern volatile bit K2_Short_Flag; 
extern volatile bit K3_Short_Flag; 
extern volatile bit K1_Long_Flag;  
extern volatile bit K3_Long_Flag;  
extern volatile bit K3_Release_Flag;
extern volatile bit A_Finished_Flag;


unsigned char K3_GetState(void)
{
    return K3_State;
}


void Key_Scan_ISR() {
    
    // --- 1. 计时中按键扫描 (K1中断, K3 A/B 扫描) ---
    if (SysMode == MODE_TIMER && TimerMode != TIMER_IDLE) {
        // 1.1 屏蔽 K2
        K2_Short_Flag = 0;
        K2_State = KEY_STATE_IDLE;
        
        // 1.2 扫描 K1 (允许长按中断)
        K1_Timer++; 
        switch (K1_State) {
            case KEY_STATE_IDLE: 
                if (K1 == 0) { K1_State = KEY_STATE_DEBOUNCE; K1_Timer = 0; }
                break;
            case KEY_STATE_DEBOUNCE:
                if (K1_Timer >= KEY_DEBOUNCE_TIME) {
                    if (K1 == 0) { K1_State = KEY_STATE_WAIT_RELEASE; K1_Timer = 0; }
                    else { K1_State = KEY_STATE_IDLE; }
                }
                break;
            case KEY_STATE_WAIT_RELEASE: 
                if (K1 == 1) { K1_State = KEY_STATE_IDLE; } 
                else if (K1_Timer >= KEY_LONG_PRESS_TIME) { K1_State = KEY_STATE_LONG_HELD; K1_Long_Flag = 1; }
                break;
            case KEY_STATE_LONG_HELD:
                if (K1 == 1) { K1_State = KEY_STATE_IDLE; }
                break;
        }

        // 1.3 扫描 K3 (计时中的复杂逻辑)
        K3_Timer++;
        switch (K3_State) {
            case KEY_STATE_IDLE: 
                 if (K3 == 0) { K3_State = KEY_STATE_DEBOUNCE; K3_Timer = 0; }
                 break;
            case KEY_STATE_DEBOUNCE:
                if (K3_Timer >= KEY_DEBOUNCE_TIME) { 
                    if (K3 == 0) { 
                        K3_State = KEY_STATE_TIMER_WAIT; 
                        K3_Timer = 0;
                        if (TimerMode == TIMER_B_COUNTING) {
                            K3_Short_Flag = 1; 
                        }
                    } else { K3_State = KEY_STATE_IDLE; }
                }
                break;
            
            case KEY_STATE_TIMER_WAIT: 
                if (TimerMode == TIMER_A_HOLD || TimerMode == TIMER_B_PAUSED_A_HOLD) {
                    if (K3 == 1) { 
                        K3_State = KEY_STATE_IDLE;
                        K3_Release_Flag = 1; 
                    }
                    else if (A_Finished_Flag) {
                        K3_State = KEY_STATE_LONG_HELD; 
                    }
                }
                else if (TimerMode == TIMER_B_COUNTING) {
                    if (K3 == 1) {
                        K3_State = KEY_STATE_IDLE;
                    }
                }
                break;
                
            case KEY_STATE_LONG_HELD: 
                if (K3 == 1) { 
                    K3_State = KEY_STATE_IDLE; 
                    K3_Release_Flag = 1; 
                }
                break;
        }
        
        return; 
    }
    

    // --- 按键 1 (K1) (标准长短按) ---
    K1_Timer++; 
    switch (K1_State) {
        case KEY_STATE_IDLE: 
            if (K1 == 0) { K1_State = KEY_STATE_DEBOUNCE; K1_Timer = 0; }
            break;
        case KEY_STATE_DEBOUNCE:
            if (K1_Timer >= KEY_DEBOUNCE_TIME) {
                if (K1 == 0) { K1_State = KEY_STATE_WAIT_RELEASE; K1_Timer = 0; }
                else { K1_State = KEY_STATE_IDLE; }
            }
            break;
        case KEY_STATE_WAIT_RELEASE: 
            if (K1 == 1) { K1_State = KEY_STATE_IDLE; K1_Short_Flag = 1; } 
            else if (K1_Timer >= KEY_LONG_PRESS_TIME) { K1_State = KEY_STATE_LONG_HELD; K1_Long_Flag = 1; }
            break;
        case KEY_STATE_LONG_HELD: 
            if (K1 == 1) { K1_State = KEY_STATE_IDLE; }
            break;
    }

    // --- 按键 2 (K2) (连发): 按下立即触发, 400ms 后 80ms 连发 ---
    K2_Timer++;
    switch (K2_State) {
        case KEY_STATE_IDLE: 
            if (K2 == 0) { K2_State = KEY_STATE_DEBOUNCE; K2_Timer = 0; }
            break;
        case KEY_STATE_DEBOUNCE: 
            if (K2_Timer >= KEY_DEBOUNCE_TIME) { 
                if (K2 == 0) { 
                    K2_State = KEY_STATE_WAIT_REPEAT; 
                    K2_Timer = 0; 
                    K2_Short_Flag = 1; 
                } 
                else { K2_State = KEY_STATE_IDLE; }
            }
            break;
        case KEY_STATE_WAIT_REPEAT: 
            if (K2 == 1) { K2_State = KEY_STATE_IDLE; } 
            else if (K2_Timer >= KEY_LONG_PRESS_TIME) { 
                K2_State = KEY_STATE_REPEAT; 
                K2_Timer = 0; 
            }
            break;
        case KEY_STATE_REPEAT: 
            if (K2 == 1) { K2_State = KEY_STATE_IDLE; }
            else if (K2_Timer >= KEY_REPEAT_RATE) { 
                K2_Timer = 0;
                K2_Short_Flag = 1; 
            }
            break;
    }

    // --- 按键 3 (K3) (模式切换) ---
    K3_Timer++;
    switch (K3_State) {
        case KEY_STATE_IDLE: 
            if (K3 == 0) { K3_State = KEY_STATE_DEBOUNCE; K3_Timer = 0; }
            break;
        case KEY_STATE_DEBOUNCE:
            if (K3_Timer >= KEY_DEBOUNCE_TIME) { 
                if (K3 == 0) { 
                    if (SysMode == MODE_SETTINGS) {
                        K3_State = KEY_STATE_WAIT_REPEAT; 
                        K3_Short_Flag = 1; 
                    } else { 
                        K3_State = KEY_STATE_TIMER_START_WAIT; 
                    }
                    K3_Timer = 0;
                } 
                else { K3_State = KEY_STATE_IDLE; }
            }
            break;
        
        case KEY_STATE_TIMER_START_WAIT: 
            if (K3 == 1) { K3_State = KEY_STATE_IDLE; } 
            else if (K3_Timer >= KEY_START_TIME) { 
                K3_State = KEY_STATE_LONG_HELD;
                K3_Long_Flag = 1; 
            }
            break;

        case KEY_STATE_WAIT_REPEAT: 
             if (K3 == 1) { K3_State = KEY_STATE_IDLE; } 
             else if (K3_Timer >= KEY_LONG_PRESS_TIME) { 
                K3_State = KEY_STATE_REPEAT; 
                K3_Timer = 0; 
             }
            break;
        case KEY_STATE_REPEAT: 
             if (K3 == 1) { K3_State = KEY_STATE_IDLE; }
             else if (K3_Timer >= KEY_REPEAT_RATE) { 
                K3_Timer = 0;
                K3_Short_Flag = 1; 
             }
            break;

        case KEY_STATE_LONG_HELD: 
            if (K3 == 1) { 
                K3_State = KEY_STATE_IDLE; 
            }
            break;
    }
}