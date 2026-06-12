#ifndef __KEY_H__
#define __KEY_H__

// --- 公开给 timer.c 调用的接口 ---
void Key_Scan_ISR(void);

// --- 按键状态定义  ---
enum {
    KEY_STATE_IDLE = 0,     
    KEY_STATE_DEBOUNCE,   
    KEY_STATE_WAIT_RELEASE, 
    KEY_STATE_WAIT_REPEAT,  
    KEY_STATE_REPEAT,       
    KEY_STATE_LONG_HELD,  
    KEY_STATE_TIMER_WAIT,   
    KEY_STATE_TIMER_START_WAIT 
};
extern volatile unsigned char K3_State;
unsigned char K3_GetState(void);

#endif