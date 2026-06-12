#include <REG52.H>
#include <intrins.h>
#include "ds18b20.h"

// 硬件引脚定义 (保持与您原理图一致，P3.7)
sbit DS18B20_DQ = P3^7;

// =================================================================
// 底层驱动部分：完全移植自您提供的 OneWire.c (验证过可用的参数)
// =================================================================

/**
  * @brief  单总线初始化 (已添加 RTOS 中断保护)
  * @retval 0:成功, 1:失败
  */
unsigned char DS18B20_Init(void)
{
    unsigned char i;
    unsigned char AckBit;

    // 【关键】关中断，防止RTOS打断复位时序
    EA = 0; 

    DS18B20_DQ = 1;
    DS18B20_DQ = 0;
    i = 247; while (--i);   // Delay 500us (移植自您的可用代码)
    DS18B20_DQ = 1;
    i = 32; while (--i);    // Delay 70us  (移植自您的可用代码)
    AckBit = DS18B20_DQ;
    i = 247; while (--i);   // Delay 500us (移植自您的可用代码)

    // 【关键】恢复中断
    EA = 1; 

    return AckBit;
}

/**
  * @brief  发送一位 (内部调用，无需加锁，由上层加锁)
  */
void DS18B20_SendBit(unsigned char Bit)
{
    unsigned char i;
    DS18B20_DQ = 0;
    i = 4; while (--i);     // Delay 10us
    DS18B20_DQ = Bit;
    i = 24; while (--i);    // Delay 50us
    DS18B20_DQ = 1;
}

/**
  * @brief  接收一位 (内部调用，无需加锁，由上层加锁)
  */
unsigned char DS18B20_ReceiveBit(void)
{
    unsigned char i;
    unsigned char Bit;
    DS18B20_DQ = 0;
    i = 2; while (--i);     // Delay 5us
    DS18B20_DQ = 1;
    i = 2; while (--i);     // Delay 5us
    Bit = DS18B20_DQ;
    i = 24; while (--i);    // Delay 50us
    return Bit;
}

/**
  * @brief  发送一个字节 (已添加 RTOS 中断保护)
  */
void DS18B20_WriteByte(unsigned char Byte)
{
    unsigned char i;
    
    // 【关键】关中断，保证这8位数据一口气发完
    EA = 0; 

    for(i=0; i<8; i++)
    {
        DS18B20_SendBit(Byte & (0x01<<i));
    }

    // 【关键】恢复中断
    EA = 1;
}

/**
  * @brief  接收一个字节 (已添加 RTOS 中断保护)
  */
unsigned char DS18B20_ReadByte(void)
{
    unsigned char i;
    unsigned char Byte = 0x00;
    
    // 【关键】关中断，保证读取过程不被打断
    EA = 0;

    for(i=0; i<8; i++)
    {
        if(DS18B20_ReceiveBit())
        {
            Byte |= (0x01<<i);
        }
    }

    // 【关键】恢复中断
    EA = 1;

    return Byte;
}

// =================================================================
// 应用层部分：适配 RTOS 的异步读取逻辑
// =================================================================

// 指令定义
#define DS18B20_SKIP_ROM            0xCC
#define DS18B20_CONVERT_T           0x44
#define DS18B20_READ_SCRATCHPAD     0xBE

/**
  * @brief  读取温度 (RTOS 专用版)
  * @retval 浮点温度值
  */
float DS18B20_ReadTemp(void)
{
    unsigned char TLSB, TMSB;
    int Temp_Int;
    float T;

    // --- 步骤 1：读取【上一次】转换的结果 ---
    // 由于加了 EA=0，这里的时序现在绝对安全，不会读出 00.0
    DS18B20_Init();
    DS18B20_WriteByte(DS18B20_SKIP_ROM);
    DS18B20_WriteByte(DS18B20_READ_SCRATCHPAD);
    
    TLSB = DS18B20_ReadByte();
    TMSB = DS18B20_ReadByte();

    // 合成数据
    Temp_Int = (TMSB << 8) | TLSB;
    T = Temp_Int / 16.0;

    // --- 步骤 2：启动【下一次】转换 ---
    // 发送转换指令后，传感器在后台工作，我们直接退出函数
    // 1秒后 RTOS 再次调度此任务时，数据就准备好了
    DS18B20_Init();
    DS18B20_WriteByte(DS18B20_SKIP_ROM);
    DS18B20_WriteByte(DS18B20_CONVERT_T);

    return T;
}