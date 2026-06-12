#ifndef __MAIN_H__
#define __MAIN_H__

#include <reg52.h> // 包含单片机头文件

// --- 1. 核心参数 (全局共享) ---

extern unsigned int param_a;
extern unsigned int param_b;

// --- 2. 状态机 (全局共享) ---
// 顶层状态机
enum { MODE_TIMER, MODE_SETTINGS }; 
extern unsigned char SysMode;

// 计时子状态机
enum { 
    TIMER_IDLE,           
    TIMER_A_HOLD,         
    TIMER_B_COUNTING,     
    TIMER_B_PAUSED_A_HOLD 
}; 
extern unsigned char TimerMode;

// 设置子状态机
enum { SETTING_A, SETTING_B };      
extern unsigned char SettingMode;

// T0 心跳开关
extern bit isCounting; 

// --- 3. 倒计时变量 (全局共享) ---
extern unsigned int Countdown_A_val;
extern unsigned int Countdown_B_val;
extern unsigned int Countdown_B_Paused_val;

// --- 4. 按键标志 (全局共享) ---
extern volatile bit K1_Short_Flag; 
extern volatile bit K2_Short_Flag; 
extern volatile bit K3_Short_Flag; 
extern volatile bit K1_Long_Flag;  
extern volatile bit K3_Long_Flag;  
extern volatile bit K3_Release_Flag; 
extern volatile bit K3_Is_Held;      
extern volatile bit A_Finished_Flag; 
extern volatile bit B_Finished_Flag; 

#endif