#include <reg52.h>
#include "i2c.h" // 引用上面的I2C函数声明

// 假设A0/A1/A2接地，写入地址为0xA0，读取地址为0xA1 [cite: 507, 527]
#define AT24C02_W_ADDR 0xA0
#define AT24C02_R_ADDR 0xA1

// 简单的毫秒延时函数 (用于等待写入完成)
void Delay_ms_AT(unsigned int ms)
{
    unsigned int i, j;
    for(i = ms; i > 0; i--)
        for(j = 110; j > 0; j--);
}

// 1. 字节写 (Byte Write) [cite: 353, 373]
void AT24C02_WriteByte(unsigned char WordAddress, unsigned char Data)
{
    I2C_Start();
    I2C_SendByte(AT24C02_W_ADDR);
    I2C_WaitAck();
    
    I2C_SendByte(WordAddress); // 字地址
    I2C_WaitAck();
    
    I2C_SendByte(Data);        // 数据
    I2C_WaitAck();
    
    I2C_Stop();
    
    // 关键：内部写周期最大5ms，必须等待 [cite: 355]
    Delay_ms_AT(5); 
}

// 2. 随机读 (Random Read) [cite: 435, 458]
unsigned char AT24C02_ReadByte(unsigned char WordAddress)
{
    unsigned char dat;
    
    // 第一步：假写 (Dummy Write) 设置地址指针
    I2C_Start();
    I2C_SendByte(AT24C02_W_ADDR);
    I2C_WaitAck();
    I2C_SendByte(WordAddress);
    I2C_WaitAck();
    
    // 第二步：重启 (Repeated Start)
    I2C_Start();
    
    // 第三步：发送读命令
    I2C_SendByte(AT24C02_R_ADDR);
    I2C_WaitAck();
    
    // 第四步：读取数据
    dat = I2C_ReadByte();
    
    // 第五步：发送非应答 (NACK) 并停止 [cite: 458, 292]
    I2C_SendAck(1); 
    I2C_Stop();
    
    return dat;
}