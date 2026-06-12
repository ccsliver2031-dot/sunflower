#include <reg52.h>

// 定义类型，方便写代码
typedef unsigned char u8;
typedef unsigned int u16;

/* * 简单延时函数 
 * 目的：让单片机别发太快，每秒发一次让我们看清楚
 */
void Delay_ms(u16 ms) {
    u16 i, j;
    for(i = ms; i > 0; i--)
        for(j = 110; j > 0; j--);
}

/* * 串口初始化函数 
 * 核心配置：定时器1工作在模式2（自动重装载），波特率9600
 */
void UART_Init() {
    SCON = 0x50;    // SCON: 模式1 (8位UART), 允许接收 (REN=1)
    
    // TMOD: 配置定时器1为模式2 (8位自动重装载)
    // 这里的 '& 0x0F' 是为了保留定时器0的配置不被破坏
    TMOD &= 0x0F;   
    TMOD |= 0x20;   
    
    // 波特率计算 (晶振 11.0592MHz, 波特率 9600)
    // 魔法数字：TL1 = TH1 = 256 - (11059200/12/32/9600) = 253 (0xFD)
    TH1 = 0xFD;     
    TL1 = 0xFD;
    PCON = 0x00; // 确保波特率不倍增
    TR1 = 1;        // 启动定时器1
  
}

/* * 发送一个字节函数 
 */
void SendByte(u8 dat) {
    SBUF = dat;     // 1. 数据放入缓冲区，硬件开始自动发送
    while(!TI);     // 2. 死循环等待，直到发送完成标志位(TI)变为1
    TI = 0;         // 3. 软件手动清零，准备下一次发送
}

/* * 发送字符串函数 
 */
void SendString(char *s) {
    while (*s != '\0') { // 只要没读到字符串结束符
        SendByte(*s);    // 发送当前字符
        s++;             // 指针后移，指向下一个字符
    }
}

void main() {
    UART_Init(); // 初始化
    
    while(1) {
        SendString("1"); // \r\n 是回车换行
        Delay_ms(1000); // 延时约1秒
    }
}