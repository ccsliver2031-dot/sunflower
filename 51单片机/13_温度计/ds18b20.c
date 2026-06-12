#include "ds18b20.h"
#include "intrins.h"

// 针对 22.1184MHz 晶振的简单微秒延时
// 如果你的温度读数不对，首先检查这里
void Delay_us(unsigned char us)
{
    // 22MHz下，单周期约 0.54us
    // 简单的循环消耗
    while(us--)
    {
        _nop_(); _nop_(); _nop_(); 
        _nop_(); _nop_();
    }
}

// --- 复位/初始化 ---
// 返回 0: 存在, 1: 不存在
bit DS18B20_Init(void)
{
    bit presence;
    DS18B20_PIN = 1;
    Delay_us(10);
    DS18B20_PIN = 0;
    Delay_us(250); // 拉低至少 480us (22Mhz下250*2us足够)
    Delay_us(250);
    
    DS18B20_PIN = 1; // 释放总线
    Delay_us(30);    // 等待 15-60us
    
    presence = DS18B20_PIN; // 读取存在脉冲 (0表示存在)
    
    Delay_us(200);   // 等待时隙结束
    Delay_us(200);
    
    return presence;
}

// --- 写一个字节 ---
void DS18B20_WriteByte(unsigned char dat)
{
    unsigned char  j;
    for(j=0; j<8; j++)
    {
        DS18B20_PIN = 0;     // 拉低开始写时隙
        Delay_us(2);         // 延时 >1us
        
        DS18B20_PIN = dat & 0x01; // 写入数据位
        
        Delay_us(30);        // 保持 60us (22Mhz下需调整)
        Delay_us(30);
        
        DS18B20_PIN = 1;     // 释放总线
        dat >>= 1;
        Delay_us(2);         // 恢复时间
    }
}

// --- 读一个字节 ---
unsigned char DS18B20_ReadByte(void)
{
    unsigned char  j, dat;
    for(j=0; j<8; j++)
    {
        dat >>= 1;
        DS18B20_PIN = 0;     // 拉低
        Delay_us(1);         // >1us
        DS18B20_PIN = 1;     // 释放，准备读取
        Delay_us(5);         // 等待数据稳定 (<15us读取)
        
        if(DS18B20_PIN) 
            dat |= 0x80;
        
        Delay_us(30);        // 等待时隙结束
        Delay_us(30);
    }
    return dat;
}

// --- 读取温度并启动下次转换 ---
int DS18B20_ReadTemp(void)
{
    unsigned char LSB, MSB;
    int temp_int;
    float temp_f;

    // 1. 读取暂存器 (读上一次的结果)
    DS18B20_Init();
    DS18B20_WriteByte(0xCC); // 跳过 ROM
    DS18B20_WriteByte(0xBE); // 读暂存器
    LSB = DS18B20_ReadByte();
    MSB = DS18B20_ReadByte();
    
    // 2. 启动下一次转换 (为下一次调用做准备)
    DS18B20_Init();
    DS18B20_WriteByte(0xCC); // 跳过 ROM
    DS18B20_WriteByte(0x44); // 启动转换
    
    // 3. 数据处理
    // 这里的 temp_int 是 16位有符号原始数据
    temp_int = MSB;
    temp_int <<= 8;
    temp_int |= LSB;
    
    // DS18B20 分辨率为 0.0625 度
    // 为了避开浮点运算库过大，可以使用定点运算
    // 方法：(原始数据 * 10) / 16  ==> (原始数据 * 5) / 8
    // 或者直接用浮点算完转整 (51单片机算这个也不慢)
    
    temp_f = temp_int * 0.0625;
    
    // 返回放大10倍的整数 (四舍五入)
    return (int)(temp_f * 10 + 0.5);
}