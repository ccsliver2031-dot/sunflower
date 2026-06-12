#include "stm32f10x.h"
#include "Delay.h"
#include "Serial.h"
#include "DHT11.h"

// --- 硬件初始化 ---
void Hardware_Init(void)
{
    // 1. 开启时钟
    // GPIOA: 火焰(PA1), LED1(PA0), LED2(PA2), 串口
    // GPIOB: DHT11(PB12)
    RCC_APB2PeriphClockCmd(RCC_APB2Periph_GPIOA, ENABLE);
    RCC_APB2PeriphClockCmd(RCC_APB2Periph_GPIOB, ENABLE);

    // 2. 配置 LED1 (PA0) -> 温度报警灯
    GPIO_InitTypeDef GPIO_InitStructure;
    GPIO_InitStructure.GPIO_Mode = GPIO_Mode_Out_PP; // 推挽输出
    GPIO_InitStructure.GPIO_Pin = GPIO_Pin_0;
    GPIO_InitStructure.GPIO_Speed = GPIO_Speed_50MHz;
    GPIO_Init(GPIOA, &GPIO_InitStructure);

    // 3. 配置 LED2 (PA2) -> 火焰报警灯
    GPIO_InitStructure.GPIO_Mode = GPIO_Mode_Out_PP; // 推挽输出
    GPIO_InitStructure.GPIO_Pin = GPIO_Pin_2;
    GPIO_Init(GPIOA, &GPIO_InitStructure);
    
    // 4. 配置 火焰传感器输入 (PA1)
	
    GPIO_InitStructure.GPIO_Mode = GPIO_Mode_IPU; // 上拉输入
    GPIO_InitStructure.GPIO_Pin = GPIO_Pin_1;
    GPIO_Init(GPIOA, &GPIO_InitStructure);

    // 5. 初始化其他
    DHT11_Init();   // 里面处理 PB12
    Serial_Init();  // 里面处理串口
    
    // 默认关灯 (假设高电平亮，初始设低)
    GPIO_ResetBits(GPIOA, GPIO_Pin_0); 
    GPIO_ResetBits(GPIOA, GPIO_Pin_2); 
}

int main(void)
{
    uint8_t temp = 0;
    uint8_t humi = 0;
    uint8_t flame = 1; 
	uint8_t i = 0; // 定义一个循环变量用来做闪烁计数

    Hardware_Init();
    
    printf("Dual Alarm System Running...\r\n");
    printf("PB12:DHT11 | PA1:Flame | PA0:TempLED | PA2:FireLED\r\n");

    while (1)
    {
        // --- 1. 采集数据 ---
        DHT11_Read_Data(&temp, &humi); // 读 PB12
        flame = GPIO_ReadInputDataBit(GPIOA, GPIO_Pin_1); // 读 PA1

        // --- 2. 串口显示 ---
        printf("T:%d C, Fire:%s\r\n", temp, (flame == 1) ? "YES" : "No");

        // --- 3. 逻辑一：温度报警 (控制 LED1 PA0) ---
        if (temp > 28) 
        {
            GPIO_SetBits(GPIOA, GPIO_Pin_0); // 亮 LED1
        }
        else 
        {
            GPIO_ResetBits(GPIOA, GPIO_Pin_0); // 灭 LED1
        }

        // --- 4. 逻辑二：火焰报警 (控制 LED2 PA2) ---
        if (flame == 1) // 0代表有火
        {
            // === 这里的代码让灯闪烁 ===
            // 循环 5 次，产生急促的闪烁效果
            for(i = 0; i < 50; i++)
            {
                GPIO_SetBits(GPIOA, GPIO_Pin_2);   // 亮
                Delay_ms(50);                      // 等 50ms
                GPIO_ResetBits(GPIOA, GPIO_Pin_2); // 灭
                Delay_ms(50);                      // 等 50ms
            }
            printf("FIRE DETECTED!!!\r\n");
        }
        else 
        {
            GPIO_ResetBits(GPIOA, GPIO_Pin_2); // 灭 LED2
        }

        Delay_s(1);
    }
}