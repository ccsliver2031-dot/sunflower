#include "os_cfg.h"
#include "key.h"

// --- 硬件引脚定义 ---
sbit K1 = P3^1;
sbit K2 = P3^0;
sbit K3 = P3^2;

// --- 按键状态机定义 ---
#define KEY_STATE_IDLE 0
#define KEY_STATE_DEBOUNCE 1
#define KEY_STATE_WAIT_RELEASE 2
#define KEY_STATE_LONG_HELD 3
#define KEY_STATE_WAIT_REPEAT 4
#define KEY_STATE_REPEAT 5
#define KEY_STATE_TIMER_START_WAIT 6
#define KEY_STATE_TIMER_WAIT 7

// --- 按键时间定义 (单位: ms) ---
#define KEY_DEBOUNCE_TIME 2
#define KEY_LONG_PRESS_TIME 40
#define KEY_REPEAT_RATE 8
#define KEY_START_TIME 20

// --- 应用程序状态定义 (逻辑依赖) ---
#define MODE_TIMER 0
#define MODE_SETTINGS 1
#define TIMER_IDLE 0
#define TIMER_A_HOLD 1
#define TIMER_B_COUNTING 2
#define TIMER_B_PAUSED_A_HOLD 3

// --- 依赖的全局变量 ---
extern volatile bit K1_Short_Flag;
extern volatile bit K2_Short_Flag;
extern volatile bit K3_Short_Flag;
extern volatile bit K1_Long_Flag;
extern volatile bit K3_Long_Flag;
extern volatile bit K3_Release_Flag;
extern volatile bit A_Finished_Flag;
extern unsigned char SysMode; 
extern unsigned char TimerMode; 

// --- 模块内部变量 ---
static volatile unsigned char K1_State = KEY_STATE_IDLE;
static volatile unsigned char K2_State = KEY_STATE_IDLE;
static volatile unsigned char K3_State = KEY_STATE_IDLE;
static volatile unsigned int K1_Timer = 0;
static volatile unsigned int K2_Timer = 0;
static volatile unsigned int K3_Timer = 0;

// --- 公开的函数 ---

unsigned char K3_GetState(void) {
    return K3_State;
}

// --- 优化的按键扫描任务 ---
void Key_Scan_Task() { 
    // === 特殊模式：倒计时运行中 ===
    if (SysMode == MODE_TIMER && TimerMode != TIMER_IDLE) {
        K2_Short_Flag = 0; 
        K2_State = KEY_STATE_IDLE; 
        
        // --- K1 扫描 (仅支持长按复位) ---
        switch (K1_State) {
            case KEY_STATE_IDLE: 
                if (K1 == 0) { K1_State = KEY_STATE_DEBOUNCE; K1_Timer = 0; }
                break;
            case KEY_STATE_DEBOUNCE:
                K1_Timer++; // 仅在此处自增
                if (K1_Timer >= KEY_DEBOUNCE_TIME) {
                    if (K1 == 0) { K1_State = KEY_STATE_WAIT_RELEASE; K1_Timer = 0; }
                    else { K1_State = KEY_STATE_IDLE; }
                }
                break;
            case KEY_STATE_WAIT_RELEASE: 
                K1_Timer++; // 仅在此处自增
                if (K1 == 1) { K1_State = KEY_STATE_IDLE; } // 运行时屏蔽K1短按
                else if (K1_Timer >= KEY_LONG_PRESS_TIME) { 
                    K1_State = KEY_STATE_LONG_HELD; 
                    K1_Long_Flag = 1; 
                }
                break;
            case KEY_STATE_LONG_HELD:
                if (K1 == 1) { K1_State = KEY_STATE_IDLE; }
                break;
        }

        // --- K3 扫描 (暂停/继续逻辑) ---
        switch (K3_State) {
            case KEY_STATE_IDLE: 
                 if (K3 == 0) { K3_State = KEY_STATE_DEBOUNCE; K3_Timer = 0; }
                 break;
            case KEY_STATE_DEBOUNCE:
                K3_Timer++;
                if (K3_Timer >= KEY_DEBOUNCE_TIME) { 
                    if (K3 == 0) { 
                        K3_State = KEY_STATE_TIMER_WAIT; K3_Timer = 0;
                        if (TimerMode == TIMER_B_COUNTING) { K3_Short_Flag = 1; }
                    } else { K3_State = KEY_STATE_IDLE; }
                }
                break;
            case KEY_STATE_TIMER_WAIT: 
                // 此状态无需 Timer 自增
                if (TimerMode == TIMER_A_HOLD || TimerMode == TIMER_B_PAUSED_A_HOLD) {
                    if (K3 == 1) { K3_State = KEY_STATE_IDLE; K3_Release_Flag = 1; }
                    else if (A_Finished_Flag) { K3_State = KEY_STATE_LONG_HELD; }
                }
                else if (TimerMode == TIMER_B_COUNTING) {
                    if (K3 == 1) { K3_State = KEY_STATE_IDLE; }
                }
                break;
            case KEY_STATE_LONG_HELD: 
                if (K3 == 1) { K3_State = KEY_STATE_IDLE; K3_Release_Flag = 1; }
                break;
        }
        return; 
    }
    
    // === 普通模式 ===
    
    // --- K1 扫描 ---
    switch (K1_State) {
        case KEY_STATE_IDLE: 
            if (K1 == 0) { K1_State = KEY_STATE_DEBOUNCE; K1_Timer = 0; }
            break;
        case KEY_STATE_DEBOUNCE:
            K1_Timer++;
            if (K1_Timer >= KEY_DEBOUNCE_TIME) {
                if (K1 == 0) { K1_State = KEY_STATE_WAIT_RELEASE; K1_Timer = 0; }
                else { K1_State = KEY_STATE_IDLE; }
            }
            break;
        case KEY_STATE_WAIT_RELEASE: 
            K1_Timer++;
            if (K1 == 1) { K1_State = KEY_STATE_IDLE; K1_Short_Flag = 1; } 
            else if (K1_Timer >= KEY_LONG_PRESS_TIME) { K1_State = KEY_STATE_LONG_HELD; K1_Long_Flag = 1; }
            break;
        case KEY_STATE_LONG_HELD: 
            if (K1 == 1) { K1_State = KEY_STATE_IDLE; }
            break;
    }

    // --- K2 扫描 ---
    switch (K2_State) {
        case KEY_STATE_IDLE: 
            if (K2 == 0) { K2_State = KEY_STATE_DEBOUNCE; K2_Timer = 0; }
            break;
        case KEY_STATE_DEBOUNCE: 
            K2_Timer++;
            if (K2_Timer >= KEY_DEBOUNCE_TIME) { 
                if (K2 == 0) { K2_State = KEY_STATE_WAIT_REPEAT; K2_Timer = 0; K2_Short_Flag = 1; } 
                else { K2_State = KEY_STATE_IDLE; }
            }
            break;
        case KEY_STATE_WAIT_REPEAT: 
            K2_Timer++;
            if (K2 == 1) { K2_State = KEY_STATE_IDLE; } 
            else if (K2_Timer >= KEY_LONG_PRESS_TIME) { K2_State = KEY_STATE_REPEAT; K2_Timer = 0; }
            break;
        case KEY_STATE_REPEAT: 
            K2_Timer++;
            if (K2 == 1) { K2_State = KEY_STATE_IDLE; }
            else if (K2_Timer >= KEY_REPEAT_RATE) { K2_Timer = 0; K2_Short_Flag = 1; }
            break;
    }

    // --- K3 扫描 ---
    switch (K3_State) {
        case KEY_STATE_IDLE: 
            if (K3 == 0) { K3_State = KEY_STATE_DEBOUNCE; K3_Timer = 0; }
            break;
        case KEY_STATE_DEBOUNCE:
            K3_Timer++;
            if (K3_Timer >= KEY_DEBOUNCE_TIME) { 
                if (K3 == 0) { 
                    if (SysMode == MODE_SETTINGS) {
                        K3_State = KEY_STATE_WAIT_REPEAT; K3_Short_Flag = 1; 
                    } else { K3_State = KEY_STATE_TIMER_START_WAIT; }
                    K3_Timer = 0;
                } 
                else { K3_State = KEY_STATE_IDLE; }
            }
            break;
        case KEY_STATE_TIMER_START_WAIT: 
            K3_Timer++;
            if (K3 == 1) { K3_State = KEY_STATE_IDLE; } 
            else if (K3_Timer >= KEY_START_TIME) { K3_State = KEY_STATE_LONG_HELD; K3_Long_Flag = 1; }
            break;
        case KEY_STATE_WAIT_REPEAT: 
             K3_Timer++;
             if (K3 == 1) { K3_State = KEY_STATE_IDLE; } 
             else if (K3_Timer >= KEY_LONG_PRESS_TIME) { K3_State = KEY_STATE_REPEAT; K3_Timer = 0; }
            break;
        case KEY_STATE_REPEAT: 
             K3_Timer++;
             if (K3 == 1) { K3_State = KEY_STATE_IDLE; }
             else if (K3_Timer >= KEY_REPEAT_RATE) { K3_Timer = 0; K3_Short_Flag = 1; }
             break;
        case KEY_STATE_LONG_HELD: 
            if (K3 == 1) { K3_State = KEY_STATE_IDLE; }
            break;
    }
}