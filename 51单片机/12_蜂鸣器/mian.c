#include <reg52.h>
sbit BEEP = P2^5;

void Timer0_Init_2kHz()
{
    TMOD &= 0xF0;      // 清除 T0 模式位
    TMOD |= 0x01;      // Timer0 模式1 16位
    TH0 = 0xFF;        // 65536 - 250 = 65286 = 0xFF06
    TL0 = 0x06;
    TF0 = 0;           // 清溢出标志
    ET0 = 1;           // 允许 Timer0 中断
    EA  = 1;           // 全局中断允许
    TR0 = 1;           // 启动 Timer0
}

void Timer0_ISR(void) interrupt 1
{
    // 每次中断会到这里，翻转 P2.5，重新装载计数值
    BEEP = ~BEEP;
    TH0 = 0xFF;
    TL0 = 0x06;
}

void main()
{
    BEEP = 0;              // 初值
    Timer0_Init_2kHz();    // 启动 2kHz 音（持续）
    while(1)
    {
        // 主循环可以做别的，蜂鸣器由中断产生
    }
}
