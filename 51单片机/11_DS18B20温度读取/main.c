#include <reg52.h>
#include "UART.h"
#include "OneWire.h"

// 简单的毫秒级延时 (用于等待转换)
void Delay_ms(unsigned int ms)
{
    unsigned int i, j;
    for(i=ms; i>0; i--)
        for(j=110; j>0; j--);
}

void main()
{
    unsigned char low, high;
    unsigned int temp_val;      // 16位原始数据
    float temp_float;           // 浮点计算用
    unsigned int int_part;      // 整数部分
    unsigned int dec_part;      // 小数部分

    UART_Init();                // 初始化串口
    UART_SendString("System Start...\r\n");
	
	 UART_SendString("1\r\n");

    while(1)
    {
        // === 1. 发送转换指令 ===
        OneWire_Init();
        OneWire_SendByte(0xCC); // 跳过ROM
        OneWire_SendByte(0x44); // 开始转换
        
        // 等待转换 (DS18B20转换需要时间，不能马上读)
        Delay_ms(1000);

        // === 2. 读取温度数据 ===
        OneWire_Init();
        OneWire_SendByte(0xCC); // 跳过ROM
        OneWire_SendByte(0xBE); // 读取暂存器
        
        low = OneWire_ReadByte();
        high = OneWire_ReadByte();

        // 合成16位数据
        temp_val = (high << 8) | low;

        // === 3. 处理负数 (严谨逻辑) ===
        if((temp_val & 0xF800) == 0xF800) // 检查符号位
        {
            UART_SendString("-");     // 打印负号
            temp_val = ~temp_val + 1; // 取反加1得到绝对值
        }
        else
        {
            // UART_SendString("+"); // 可选：正数打印加号
        }

        // === 4. 计算整数和小数 ===
        // 精度为 0.0625
        temp_float = temp_val * 0.0625;
        
        int_part = (unsigned int)temp_float; 
        // 取出两位小数：(25.625 - 25) * 100 = 62.5 -> 62
        dec_part = (unsigned int)((temp_float - int_part) * 100);

        // === 5. 打印显示 ===
        UART_SendString("Temp: ");
        UART_SendNumber(int_part, 2); // 整数部分
        UART_SendString(".");         // 小数点
        
        // 如果小数小于10，补个0 (比如 25.06)
        if(dec_part < 10) UART_SendNumber(0, 1);
        
        UART_SendNumber(dec_part, 2); // 小数部分
        UART_SendString(" C\r\n");
    }
}