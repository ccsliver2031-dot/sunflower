#include <reg52.h>

// 引用外部函数的声明 (也可以做成 .h 文件)
extern void UART_Init();
extern void SendString(char *s);
extern void SendNumber(unsigned char num);
extern unsigned char AT24C02_ReadByte(unsigned char WordAddress);
extern void AT24C02_WriteByte(unsigned char WordAddress, unsigned char Data);

void main()
{
    unsigned char boot_count = 0;
    
    UART_Init(); // 初始化串口

    
    // 1. 读取地址 0 处存储的开机次数 [cite: 435]
    boot_count = AT24C02_ReadByte(0);
    
    // 2. 次数 + 1
    boot_count++;
    
    // 3. 将新次数写回地址 0 [cite: 353]
    AT24C02_WriteByte(0, boot_count);
    
    // 4. 打印结果
    while(1)
    {
        SendString("Boot Count: ");
        SendNumber(boot_count);
        SendString("\r\n");
        
        // 延时一下，防止刷屏太快
        {
            unsigned int i, j;
            for(i = 1000; i > 0; i--)
                for(j = 110; j > 0; j--);
        }
    }
}