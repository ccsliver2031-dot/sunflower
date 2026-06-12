#include <reg52.h>

// 1. 引脚定义 (与原代码sbit定义一致)
sbit LED = P2^0;
sbit KEY = P3^0;

// 2. 按键状态定义
#define KEY_PRESSED  0
#define KEY_RELEASED 1

// 3. 时间定义 (单位: 10ms)
#define DEBOUNCE_TIME   2   // 2 * 10ms = 20ms 消抖时间
#define LONG_PRESS_TIME 100 // 100 * 10ms = 1秒 长按阈值

// 4. 全局变量和标志位
bit led_state = 0; // 0:关闭, 1:闪烁

// volatile bit g_tick_10ms = 0; // 10ms滴答标志 (注: Keil C51的bit类型默认全局可见)
bit g_key_short_press = 0; // 短按标志
bit g_key_long_press = 0;  // 长按标志


/**
 * @brief 定时器0初始化
 * @details 配置为16位定时器, 10ms中断一次 (基于12MHz晶振)
 */
void timer0_init() {
    TMOD = (TMOD & 0xF0) | 0x01; // TMOD设置: Timer0为模式1 (16位)
    
    // 10ms定时 (12MHz晶振, 10000个机器周期)
    // 重装载值 = 65536 - 10000 = 55536 = 0xD8F0
    TH0 = 0xD8;
    TL0 = 0xF0;
    
    ET0 = 1; // 允许Timer0中断
    EA  = 1; // 开启总中断
    TR0 = 1; // 启动Timer0
}

/**
 * @brief 按键闪烁任务 (在主循环中由10ms节拍驱动)
 * @details 此函数需要每10ms被调用一次
 */
void led_blink_task() {
    static unsigned char blink_cnt = 0; // 静态变量, 用于10ms计数

    if (led_state == 1) { // 闪烁模式
        blink_cnt++;
        if (blink_cnt >= 5) { // 5 * 10ms = 50ms 翻转
            blink_cnt = 0;
            LED = ~LED; // 翻转LED
        }
    } else { // 关闭模式
        LED = 1; // 保持LED熄灭 (假设高电平熄灭)
        blink_cnt = 0;
    }
}

/**
 * @brief 主函数
 */
void main() {
    LED = 1; // 初始化LED为熄灭
    timer0_init(); // 初始化定时器
    
    while (1) { // 主循环 (非阻塞)
        
        // 1. 检查按键事件标志 (由中断置位)
        if (g_key_short_press) {
            g_key_short_press = 0; // 清除标志
            led_state = 1;         // 切换到闪烁状态
        }
        
        if (g_key_long_press) {
            g_key_long_press = 0;  // 清除标志
            led_state = 0;         // 切换到关闭状态
        }

        // 2. 检查10ms节拍标志 (由中断置位, 原代码中 g_tick_10ms 在 C51 中可省略)
        //    在 C51 中，只要中断在运行，主循环的逻辑就可以直接执行。
        //    但为了逻辑清晰，我们把led_blink_task放在外面。
        //    实际上，led_blink_task的逻辑在中断中处理会更精确。
        //    (为保持主循环/中断分离，我们采用如下“优化”结构)
        
        // (注: 在C51中，如果main循环无事可做，CPU会空转)
        // (led_blink_task的逻辑已移入中断，见下)

        // ** 再次优化：将LED闪烁也移入中断，主循环只处理状态切换 **
    }
}


/**
 * @brief 定时器0中断服务程序
 * @details 每10ms执行一次
 */
void timer0_isr() interrupt 1 {
    // 1. 重装定时器初值，准备下一次10ms
    TH0 = 0xD8;
    TL0 = 0xF0;
    
    // 2. LED闪烁控制 (每10ms执行一次)
    //    将led_blink_task的逻辑直接放入ISR，效率最高
    {
        static unsigned char blink_cnt = 0;
        if (led_state == 1) { // 闪烁模式
            blink_cnt++;
            if (blink_cnt >= 50) { // 5 * 10ms = 50ms
                blink_cnt = 0;
                LED = ~LED;
            }
        } else { // 关闭模式
            LED = 1; // 保持熄灭
            blink_cnt = 0;
        }
    }

    // 3. 按键扫描状态机 (每10ms执行一次)
    {
        static unsigned int key_timer_cnt = 0;
        static enum { IDLE, DEBOUNCE, PRESSED, LONG_PRESS } key_state = IDLE;

        switch (key_state) {
            case IDLE: // 状态1: 空闲
                if (KEY == KEY_PRESSED) {
                    key_state = DEBOUNCE;
                    key_timer_cnt = 0;
                }
                break;
                
            case DEBOUNCE: // 状态2: 消抖
                key_timer_cnt++;
                if (key_timer_cnt >= DEBOUNCE_TIME) {
                    if (KEY == KEY_PRESSED) {
                        key_state = PRESSED; // 确认按下
                        key_timer_cnt = 0;
                    } else {
                        key_state = IDLE; // 抖动干扰, 返回空闲
                    }
                }
                break;
                
            case PRESSED: // 状态3: 已按下 (等待长按或释放)
                key_timer_cnt++;
                if (KEY == KEY_RELEASED) { // 释放 (短按)
                    g_key_short_press = 1; // 置位短按标志
                    key_state = IDLE;
                } else if (key_timer_cnt >= LONG_PRESS_TIME) { // 按下超时 (长按)
                    g_key_long_press = 1; // 置位长按标志
                    key_state = LONG_PRESS;
                }
                break;
                
            case LONG_PRESS: // 状态4: 长按已触发
                if (KEY == KEY_RELEASED) {
                    key_state = IDLE; // 等待释放后返回空闲
                }
                break;
        }
    }
}