#include <reg52.h>
#include "UART.h"

/**
 * @brief  串口初始化 9600bps @ 11.0592MHz
 */
void UART_Init()
{
    SCON = 0x50;    // 模式1, 允许接收
    TMOD &= 0x0F;
    TMOD |= 0x20;   // 定时器1模式2
    TH1 = 0xFD;     // 波特率设置
    TL1 = 0xFD;
    PCON = 0x00;    // 波特率不倍增
    TR1 = 1;        // 启动定时器
    ES = 1;         // 开启串口中断
    EA = 1;         // 开启总中断
}

void UART_SendByte(unsigned char Byte)
{
    SBUF = Byte;
    while(TI == 0);
    TI = 0;
}

void UART_SendString(char *String)
{
    while(*String != '\0')
    {
        UART_SendByte(*String);
        String++;
    }
}

// 内部使用的次方函数
int UART_Pow(int X, int Y)
{
    int Result = 1;
    while(Y--) { Result *= X; }
    return Result;
}

void UART_SendNumber(unsigned int Number, unsigned char Length)
{
    unsigned char i;
    for(i = 0; i < Length; i++)
    {
        UART_SendByte(Number / UART_Pow(10, Length - i - 1) % 10 + '0');
    }
}

// 串口中断接收 (虽然main里没用到接收，但留着以备后用)
void UART_Routine() interrupt 4
{
    if(RI == 1)
    {
        RI = 0;
        // 可以在这里处理接收数据
    }
}