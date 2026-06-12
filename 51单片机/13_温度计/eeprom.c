#include "eeprom.h"
#include "intrins.h"

// 引用全局变量以便存取
extern int Alarm_Temp_Limit;
extern unsigned char Alarm_Clock_H;
extern unsigned char Alarm_Clock_M;

// --- I2C 微秒延时 (针对 22Mhz 调整) ---
void I2C_Delay()
{
    _nop_(); _nop_(); _nop_(); _nop_();
}

// --- I2C 起始信号 ---
void I2C_Start()
{
    I2C_SDA = 1;
    I2C_SCL = 1;
    I2C_Delay();
    I2C_SDA = 0;
    I2C_Delay();
    I2C_SCL = 0;
}

// --- I2C 停止信号 ---
void I2C_Stop()
{
    I2C_SDA = 0;
    I2C_SCL = 1;
    I2C_Delay();
    I2C_SDA = 1;
    I2C_Delay();
}

// --- I2C 发送字节 ---
void I2C_SendByte(unsigned char byte)
{
    unsigned char i;
    for(i=0; i<8; i++)
    {
        I2C_SDA = byte & (0x80 >> i);
        I2C_Delay();
        I2C_SCL = 1;
        I2C_Delay();
        I2C_SCL = 0;
        I2C_Delay();
    }
}

// --- I2C 读取字节 ---
unsigned char I2C_ReceiveByte()
{
    unsigned char i, byte = 0;
    I2C_SDA = 1; // 释放总线
    for(i=0; i<8; i++)
    {
        I2C_SCL = 1;
        I2C_Delay();
        if(I2C_SDA) byte |= (0x80 >> i);
        I2C_SCL = 0;
        I2C_Delay();
    }
    return byte;
}

// --- I2C 发送应答 ---
void I2C_SendAck(bit ack)
{
    I2C_SDA = ack;
    I2C_Delay();
    I2C_SCL = 1;
    I2C_Delay();
    I2C_SCL = 0;
    I2C_Delay();
}

// --- I2C 等待应答 ---
bit I2C_WaitAck()
{
    bit ack;
    I2C_SDA = 1;
    I2C_Delay();
    I2C_SCL = 1;
    I2C_Delay();
    ack = I2C_SDA;
    I2C_SCL = 0;
    I2C_Delay();
    return ack;
}

// ================= AT24C02 操作函数 =================

void I2C_Init(void)
{
    I2C_SCL = 1;
    I2C_SDA = 1;
}

void AT24C02_WriteByte(unsigned char addr, unsigned char dat)
{
    I2C_Start();
    I2C_SendByte(0xA0); // 设备地址 + 写
    I2C_WaitAck();
    I2C_SendByte(addr); // 存储地址
    I2C_WaitAck();
    I2C_SendByte(dat);  // 数据
    I2C_WaitAck();
    I2C_Stop();
    
    // 重要：物理写入需要时间 (~5ms)
    // 简单的阻塞延时，保证写入完成
    {
        unsigned int i = 2000; 
        while(i--); 
    }
}

unsigned char AT24C02_ReadByte(unsigned char addr)
{
    unsigned char dat;
    I2C_Start();
    I2C_SendByte(0xA0); // 伪写，为了发送地址
    I2C_WaitAck();
    I2C_SendByte(addr);
    I2C_WaitAck();
    
    I2C_Start();        // 再次起始
    I2C_SendByte(0xA1); // 设备地址 + 读
    I2C_WaitAck();
    dat = I2C_ReceiveByte();
    I2C_SendAck(1);     // 非应答，结束读取
    I2C_Stop();
    return dat;
}

// ================= 业务逻辑封装 =================

// 上电调用：读取保存的参数
void System_Load_Settings(void)
{
    unsigned char temp_h, temp_l;
    
    temp_h = AT24C02_ReadByte(ADDR_TEMP_LIMIT_H);
    temp_l = AT24C02_ReadByte(ADDR_TEMP_LIMIT_L);
    
    // 合成 16位 整数
    Alarm_Temp_Limit = (temp_h << 8) | temp_l;
    
    // 防止第一次使用读出来是乱码 (0xFF)，设置个默认值
    if(Alarm_Temp_Limit > 1000 || Alarm_Temp_Limit < 0) Alarm_Temp_Limit = 300; // 默认30.0度
    
    Alarm_Clock_H = AT24C02_ReadByte(ADDR_ALARM_H);
    if(Alarm_Clock_H > 23) Alarm_Clock_H = 12;
    
    Alarm_Clock_M = AT24C02_ReadByte(ADDR_ALARM_M);
    if(Alarm_Clock_M > 59) Alarm_Clock_M = 0;
}

// 模式切换时调用：保存参数
void System_Save_Settings(void)
{
    AT24C02_WriteByte(ADDR_TEMP_LIMIT_H, Alarm_Temp_Limit >> 8);
    AT24C02_WriteByte(ADDR_TEMP_LIMIT_L, Alarm_Temp_Limit & 0xFF);
    AT24C02_WriteByte(ADDR_ALARM_H, Alarm_Clock_H);
    AT24C02_WriteByte(ADDR_ALARM_M, Alarm_Clock_M);
}

// 触发报警时调用：记录时间和温度
void System_Record_Alarm(unsigned char *time_data, int temp_val)
{

    // 写入时间: 年月日时分秒 (Time_Buf[6] ~ Time_Buf[0])
    // 注意：Time_Buf 顺序是 秒,分,时,日,月,周,年
    // 我们可以按顺序存，或者重新排列。这里简单按地址递增存。
    
    // 存时间 (6个字节)
    AT24C02_WriteByte(ADDR_LOG_BASE + 0, time_data[6]); // 年
    AT24C02_WriteByte(ADDR_LOG_BASE + 1, time_data[4]); // 月
    AT24C02_WriteByte(ADDR_LOG_BASE + 2, time_data[3]); // 日
    AT24C02_WriteByte(ADDR_LOG_BASE + 3, time_data[2]); // 时
    AT24C02_WriteByte(ADDR_LOG_BASE + 4, time_data[1]); // 分
    AT24C02_WriteByte(ADDR_LOG_BASE + 5, time_data[0]); // 秒
    
    // 存温度 (2个字节)
    AT24C02_WriteByte(ADDR_LOG_BASE + 6, temp_val >> 8);
    AT24C02_WriteByte(ADDR_LOG_BASE + 7, temp_val & 0xFF);
}