#include <reg52.h>

sbit LED = P2^0; // 根据你的板子修改引脚

unsigned char Counter = 0; // 计数值 (0-100)
unsigned char Compare = 0; // 比较值 (占空比，决定亮度)

/**
 * 定时器0初始化
 * 设定每 100us 中断一次 (假设晶振 11.0592MHz)
 * 这样 PWM 的周期就是 100us * 100 = 10ms (100Hz)，人眼完全看不出闪烁
 */
void Timer0_Init()
{
    TMOD &= 0xF0; // 清除T0配置
    TMOD |= 0x01; // 配置T0为模式1 (16位定时器)
    
    // 赋初值，100us @ 11.0592MHz -> 65536 - 92 (近似值)
    // 实际上只要够快就行，不一定要极其精准
    TL0 = 0xA4; 
    TH0 = 0xFF;
    
    TR0 = 1; // 启动定时器
    ET0 = 1; // 开启定时器中断
    EA = 1;  // 开启总中断
}

/**
 * 简单的延时函数，用于控制呼吸的速度
 */
void Delay(unsigned int t)
{
    while(t--);
}

void main()
{
    Timer0_Init();
    
    while(1)
    {
        // 1. 慢慢变亮 (占空比从 0 增加到 100)
        for(Compare = 0; Compare < 100; Compare++)
        {
            Delay(500); // 延时一会，让你看清变化的过程
        }
        
        // 2. 慢慢变暗 (占空比从 100 减少到 0)
        for(Compare = 100; Compare > 0; Compare--)
        {
            Delay(500);
        }
    }
}

/**
 * 定时器0 中断服务函数
 * 这里是 PWM 的发动机，每 100us 进来一次
 */
void Timer0_Routine() interrupt 1
{
    // 重新装载初值 (模式1需要手动重装)
    TL0 = 0xA4; 
    TH0 = 0xFF;
    
    Counter++;
    if(Counter >= 100) // 周期结束，归零
    {
        Counter = 0;
    }
    
    // --- 核心 PWM 逻辑 ---
    if(Counter < Compare)
    {
        LED = 0; // 点亮 (假设低电平点亮)
    }
    else
    {
        LED = 1; // 熄灭
    }
}