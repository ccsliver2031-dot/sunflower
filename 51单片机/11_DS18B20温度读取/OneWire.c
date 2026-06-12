#include <reg52.h>
#include <intrins.h>
#include "OneWire.h"

// 引脚定义 (根据你的实际接线修改)
sbit DQ = P3^7;

/**
 * @brief  精准微秒延时 (基于11.0592MHz, 实测约12us/单位)
 * @param  us 输入n，实际延时约 n * 12us
 */
void Delay_10us(unsigned int us)
{
    while(us--)
    {
        unsigned char i = 2;
        while (--i);
    }
}

/**
 * @brief  复位初始化
 * @return 0:成功, 1:失败
 */
unsigned char OneWire_Init()
{
    unsigned char ack_bit;
    
    DQ = 1;
    DQ = 0;             // 拉低总线
    Delay_10us(50);     // 延时约600us (要求>480us)
    DQ = 1;             // 释放总线
    Delay_10us(6);      // 延时约70us (等待DS18B20应答)
    
    if(DQ == 0) ack_bit = 0; // 读到低电平，有人应答
    else        ack_bit = 1; // 读到高电平，无人应答
    
    Delay_10us(40);     // 补足时隙
    return ack_bit;
}

/**
 * @brief  发送一个字节 (LSB先行)
 */
void OneWire_SendByte(unsigned char dat)
{
    unsigned char i;
    for(i=0; i<8; i++)
    {
        DQ = 0;         // 拉低开始
        // _nop_() 是极短延时(1us)，微调时序
        _nop_(); _nop_(); 
        
        if(dat & 0x01)  // 写1
        {
            DQ = 1;     // 必须在15us内释放！
            Delay_10us(6);
        }
        else            // 写0
        {
            Delay_10us(6); // 保持低电平60us以上
            DQ = 1;
        }
        dat >>= 1;      // 下一位
    }
}

/**
 * @brief  读取一个字节 (LSB先行)
 */
unsigned char OneWire_ReadByte()
{
    unsigned char i, dat = 0;
    for(i=0; i<8; i++)
    {
        dat >>= 1;
        DQ = 0;         // 拉低开始
        _nop_(); _nop_(); 
        DQ = 1;         // 释放，准备读取
        _nop_(); _nop_(); // 等待数据稳定
        
        if(DQ) dat |= 0x80; // 如果读到1，置最高位
        
        Delay_10us(6);  // 等待时隙结束
    }
    return dat;
}