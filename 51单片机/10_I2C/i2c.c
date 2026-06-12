#include <reg52.h>
#include <intrins.h>

// 根据你的硬件定义引脚
sbit SDA = P2^0;
sbit SCL = P2^1;

// 短延时，适配I2C时序
void I2C_Delay()
{
    _nop_(); _nop_(); _nop_(); _nop_();
}

// 1. 起始信号: SCL高电平期间，SDA从高变低 [cite: 259, 260]
void I2C_Start()
{
    SDA = 1;
    SCL = 1;
    I2C_Delay();
    SDA = 0;
    I2C_Delay();
    SCL = 0; // 钳住总线，准备发送数据
}

// 2. 停止信号: SCL高电平期间，SDA从低变高 [cite: 259, 262]
void I2C_Stop()
{
    SDA = 0;
    SCL = 1;
    I2C_Delay();
    SDA = 1;
    I2C_Delay();
}

// 3. 发送一个字节 (MSB先行) [cite: 269, 270]
void I2C_SendByte(unsigned char Byte)
{
    unsigned char i;
    for(i = 0; i < 8; i++)
    {
        SCL = 0; // 允许SDA改变 [cite: 270, 276]
        if(Byte & 0x80) SDA = 1;
        else SDA = 0;
        
        SCL = 1; // 通知从机读取 [cite: 274]
        I2C_Delay();
        SCL = 0;
        Byte <<= 1;
    }
}

// 4. 读取一个字节
unsigned char I2C_ReadByte()
{
    unsigned char i, dat = 0;
    SDA = 1; // 主机释放SDA线，设为输入模式
    for(i = 0; i < 8; i++)
    {
        SCL = 1; // 此时从机数据稳定有效
        I2C_Delay();
        dat <<= 1;
        if(SDA) dat |= 0x01;
        SCL = 0;
        I2C_Delay();
    }
    return dat;
}

// 5. 等待应答 (ACK) [cite: 279, 291]
// 返回 0:应答(成功), 1:非应答(失败)
unsigned char I2C_WaitAck()
{
    unsigned char ack;
    SDA = 1; // 释放SDA
    I2C_Delay();
    SCL = 1;
    I2C_Delay();
    
    if(SDA) ack = 1; // 读到高电平，说明从机没拉低，无应答
    else    ack = 0; // 读到低电平，有应答
    
    SCL = 0;
    I2C_Delay();
    return ack;
}

// 6. 发送应答 (ACK/NACK) [cite: 292]
// ack=0: 发送ACK, ack=1: 发送NACK
void I2C_SendAck(unsigned char ack)
{
    if(ack) SDA = 1;
    else    SDA = 0;
    
    SCL = 1;
    I2C_Delay();
    SCL = 0;
    I2C_Delay();
    SDA = 1; // 释放总线
}