#include <reg51.h>

sbit K_1 = P3^0;  // 按键连接到P3.0
sbit LED = P2^0;  // LED连接到P2.0

// 1ms 定时器延时 (假设晶振为 11.0592MHz)
void timer_delay(unsigned int ms)
{
    unsigned int i;
    for (i = 0; i < ms; i++)
    {
        TH0 = 0xFC;  // 设置定时器初值 (1000 * 1.085us ≈ 1ms)
        TL0 = 0x18;  
        TR0 = 1;     // 启动定时器
        while (TF0 == 0);  // 等待定时器溢出
        TF0 = 0;     // 清除溢出标志
        TR0 = 0;     // 停止定时器
    }
}

// 修正后的按键检测函数
void key_scan()
{
    static unsigned int t = 0;  // 用于计数按键按下的时间
    static bit led_state = 0;   // 记录LED的当前状态（0：灭，1：亮）
    static bit long_press_triggered = 0; // 长按触发标志，防止重复触发

    // 1. 检测按键按下
    if (K_1 == 0)  
    {
        // 使用1ms延时作为扫描间隔和计时单位
        timer_delay(1); 
        
        // 再次确认按键是否仍然按下 (简单的软件去抖)
        if (K_1 == 0) 
        {
            if (t < 1000) // 累加时间，直到达到阈值
            {
                 t++;
            }

            // 2. 判断是否达到长按时间，并且本次长按尚未触发过
            if (t >= 1000 && long_press_triggered == 0)
            {
                led_state = !led_state;  // 翻转LED状态
                LED = led_state;         // 更新LED
                long_press_triggered = 1; // 标记为已触发
            }
        }
    }
    // 3. 检测按键释放
    else 
    {
        t = 0; // 按键释放，计数器清零
        long_press_triggered = 0; // 释放按键，重置触发标志
    }
}

void main()
{
    P2 = 0xFF;  // (重要) 初始化P2端口，LED默认熄灭
    P3 = 0xFF;  // (重要) 设置P3为输入模式 (必须写入1)

    // 设置定时器
    TMOD = 0x01;  // 设置定时器0为模式1（16位计数器）

    while (1)  // 无限循环，保持监测按键
    {
        key_scan();  // 调用按键检测函数
    }
}