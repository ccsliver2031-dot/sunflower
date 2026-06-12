#include "stm32f10x.h"
#include "Delay.h"


// --- 所有的初始化配置写在这里 ---
void Hardware_Init(void)
{
    // 比如以后要初始化 串口、ADC、PWM，都在这里调用
    // 目前先留空，或者只开启 GPIOA 的时钟
   
}

int main(void)
{
    Hardware_Init(); // 硬件初始化

    while (1)
    {
        // --- 你的主逻辑写在这里 ---
        
        // 测试代码：防止程序跑飞，先闪个灯证明活着
        // (假设你还是用 PA0 接灯)
        // GPIO_WriteBit(GPIOA, GPIO_Pin_0, Bit_RESET);
        // Delay_ms(500);
        // GPIO_WriteBit(GPIOA, GPIO_Pin_0, Bit_SET);
        // Delay_ms(500);
    }
}

