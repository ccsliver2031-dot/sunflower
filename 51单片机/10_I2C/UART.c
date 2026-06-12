#include <reg52.h>

void UART_Init()
{
    SCON = 0x50;   // 模式1
    TMOD &= 0x0F;
    TMOD |= 0x20;  // 定时器1模式2
    TH1 = 0xFD;    // 9600波特率 (11.0592MHz)
    TL1 = 0xFD;
    TR1 = 1;
    ES  = 0;       // 这里不需要接收中断，咱们只打印
    EA  = 1;
}

void SendByte(unsigned char dat)
{
    SBUF = dat;
    while(!TI);
    TI = 0;
}

// 辅助函数：发送数字 (0-255)
void SendNumber(unsigned char num)
{
    unsigned char bai, shi, ge;
    bai = num / 100;
    shi = num % 100 / 10;
    ge  = num % 10;
    
    if(bai) SendByte(bai + '0'); // 如果百位是0就不显示
    if(bai || shi) SendByte(shi + '0'); // 如果百位或十位有值才显示
    SendByte(ge + '0');
}

void SendString(char *s)
{
    while(*s)
    {
        SendByte(*s++);
    }
}