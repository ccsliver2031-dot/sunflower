#include "stm32f10x.h"
#include "Delay.h"

// 定义数据引脚
#define DHT11_IO GPIOB
#define DHT11_PIN GPIO_Pin_12

// --- 内部辅助函数：改变引脚模式 ---
// 设为输出模式 (推挽)
void DHT11_Mode_Out_PP(void)
{
    GPIO_InitTypeDef GPIO_InitStructure;
    GPIO_InitStructure.GPIO_Mode = GPIO_Mode_Out_PP;
    GPIO_InitStructure.GPIO_Pin = DHT11_PIN;
    GPIO_InitStructure.GPIO_Speed = GPIO_Speed_50MHz;
    GPIO_Init(DHT11_IO, &GPIO_InitStructure);
}
// 设为输入模式 (上拉/浮空)
void DHT11_Mode_IPU(void)
{
    GPIO_InitTypeDef GPIO_InitStructure;
    GPIO_InitStructure.GPIO_Mode = GPIO_Mode_IPU; // 上拉输入更稳定
    GPIO_InitStructure.GPIO_Pin = DHT11_PIN;
    GPIO_Init(DHT11_IO, &GPIO_InitStructure);
}

// --- 初始化 DHT11 ---
void DHT11_Init(void)
{
    RCC_APB2PeriphClockCmd(RCC_APB2Periph_GPIOB, ENABLE); // 开启 GPIOB 时钟
    DHT11_Mode_Out_PP();
    GPIO_SetBits(DHT11_IO, DHT11_PIN); // 拉高，空闲状态
}

// --- 复位并检测 DHT11 是否存在 ---
// 返回 1:未检测到, 0:检测到
uint8_t DHT11_Check(void)
{
    DHT11_Mode_Out_PP();
    GPIO_ResetBits(DHT11_IO, DHT11_PIN); // 1. 主机拉低至少 18ms
    Delay_ms(20);
    GPIO_SetBits(DHT11_IO, DHT11_PIN);   // 2. 主机拉高
    Delay_us(30);
    
    DHT11_Mode_IPU(); // 3. 转为输入模式，准备听 DHT11 说话
    
    // 4. 等待 DHT11 拉低 (响应信号)
    // 如果一直不拉低(超时)，说明坏了
    uint8_t retry = 0;
    while (GPIO_ReadInputDataBit(DHT11_IO, DHT11_PIN) == 1 && retry < 100)
    {
        retry++;
        Delay_us(1);
    }
    if(retry >= 100) return 1; // 超时未响应

    retry = 0;
    // 5. 等待 DHT11 再拉高 (响应结束)
    while (GPIO_ReadInputDataBit(DHT11_IO, DHT11_PIN) == 0 && retry < 100)
    {
        retry++;
        Delay_us(1);
    }
    if(retry >= 100) return 1;

    return 0; // 检测成功
}

// --- 读取一个位 (0 或 1) ---
uint8_t DHT11_Read_Bit(void)
{
    uint8_t retry = 0;
    // 等待上一位的高电平结束，变成低电平
    while(GPIO_ReadInputDataBit(DHT11_IO, DHT11_PIN) == 1 && retry < 100)
    {
        retry++;
        Delay_us(1);
    }
    retry = 0;
    // 等待低电平结束 (这是数据开始前的准备)
    while(GPIO_ReadInputDataBit(DHT11_IO, DHT11_PIN) == 0 && retry < 100)
    {
        retry++;
        Delay_us(1);
    }
    
    // 关键点：高电平持续多久？
    // 26-28us -> 表示 0
    // 70us    -> 表示 1
    Delay_us(40); // 延时 40us 后再看
    
    if(GPIO_ReadInputDataBit(DHT11_IO, DHT11_PIN) == 1)
        return 1; // 40us后还是高，说明是长脉冲(1)
    else
        return 0; // 40us后变低了，说明是短脉冲(0)
}

// --- 读取一个字节 ---
uint8_t DHT11_Read_Byte(void)
{
    uint8_t i, dat;
    dat = 0;
    for (i=0; i<8; i++) 
    {
        dat <<= 1; 
        dat |= DHT11_Read_Bit();
    }
    return dat;
}

// --- 读取完整数据 ---
// temp: 存放温度, humi: 存放湿度
// 返回 0 成功, 1 失败
uint8_t DHT11_Read_Data(uint8_t *temp, uint8_t *humi)
{
    uint8_t buf[5]; // 存放5个字节数据：湿高+湿低+温高+温低+校验
    uint8_t i;
    
    DHT11_Check(); // 复位
    
    for(i=0; i<5; i++)
    {
        buf[i] = DHT11_Read_Byte();
    }
    
    // 校验：前4个字节之和应该等于第5个字节
    if((buf[0] + buf[1] + buf[2] + buf[3]) == buf[4])
    {
        *humi = buf[0]; // 湿度整数部分
        *temp = buf[2]; // 温度整数部分
        return 0;
    }
    else return 1;
}