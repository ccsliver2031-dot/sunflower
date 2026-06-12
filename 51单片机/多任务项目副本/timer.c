
#include "main.h"    
#include "config.h"  
#include "key.h"     
#include "display.h" 


void Init_Timer0() {
    TMOD &= 0xF0; 
    TMOD |= 0x01; // T0 模式1 (16位)
    TH0 = (65536 - 1000) / 256; 
    TL0 = (65536 - 1000) % 256;
    ET0 = 1; 
    TR0 = 1; 
    EA = 1;  
}

void Timer0_ISR() interrupt 1 {
    // 1. T0 重装
    TH0 = (65536 - 1000) / 256; 
    TL0 = (65536 - 1000) % 256;
    
    // 2. 按键扫描
    Key_Scan_ISR(); 
    
    // 3. 数码管扫描
    Display_Scan_ISR();
    
    // 4. 闪烁计时器
    Display_Update_FlashTimer(); // 调用显示模块的闪烁计时器

    // 5. 倒计时心跳 (100ms)
    { 
        static unsigned int countdown_100ms_timer = 0; 
        
        if (isCounting) {
            if (++countdown_100ms_timer >= 100) { 
                countdown_100ms_timer = 0;
                
                if (Countdown_A_val > 0) {
                    Countdown_A_val--;
                    if (Countdown_A_val == 0) { 
                        isCounting = 0; 
                        A_Finished_Flag = 1; 
                        
                        // 刹车机制: A 阶段结束
                        if (K3 == 0) {
                            K3_State = KEY_STATE_LONG_HELD;
                        } else {
                            K3_State = KEY_STATE_IDLE;
                        }
                    }
                }
                else if (Countdown_B_val > 0) {
                    Countdown_B_val--;
                    if (Countdown_B_val == 0) { 
                        isCounting = 0; 
                        B_Finished_Flag = 1; 
                        K3_State = KEY_STATE_IDLE; 
                    }
                }
            }
        } else {
            countdown_100ms_timer = 0;
        }
    }
}