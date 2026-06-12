#include "lcd1602.h"

// 简单的延时函数，用于LCD时序保持
void LCD_Delay()
{
    unsigned char i, j;
    // 适当调整延时，LCD1602速度较慢
    i = 2;
    j = 239;
    do
    {
        while (--j);
    } while (--i);
}

// --- 写命令 ---
void LCD_WriteCommand(unsigned char cmd)
{
    LCD_RS = 0; // 写命令
    LCD_RW = 0; // 写操作
    LCD_DATA_PORT = cmd;
    LCD_EN = 1;
    LCD_Delay();
    LCD_EN = 0;
    LCD_Delay();
}

// --- 写数据 ---
void LCD_WriteData(unsigned char dat)
{
    LCD_RS = 1; // 写数据
    LCD_RW = 0; // 写操作
    LCD_DATA_PORT = dat;
    LCD_EN = 1;
    LCD_Delay();
    LCD_EN = 0;
    LCD_Delay();
}

// --- 初始化 LCD1602 ---
void LCD_Init(void)
{
    LCD_WriteCommand(0x38); // 8位数据接口，两行显示，5x7点阵
    LCD_WriteCommand(0x0C); // 显示开，光标关，闪烁关
    LCD_WriteCommand(0x06); // 数据读写操作后，光标自动加1
    LCD_WriteCommand(0x01); // 清屏
}

// --- 清屏 ---
void LCD_Clear(void)
{
    LCD_WriteCommand(0x01);
}

// --- 在指定位置显示一个字符 ---
// x: 1~16, y: 1~2
void LCD_ShowChar(unsigned char x, unsigned char y, char dat)
{
    unsigned char addr;
    if (y == 1)
        addr = 0x80 + (x - 1);
    else
        addr = 0x80 + 0x40 + (x - 1);
    LCD_WriteCommand(addr);
    LCD_WriteData(dat);
}

// --- 在指定位置显示字符串 ---
void LCD_ShowString(unsigned char x, unsigned char y, char *str)
{
    unsigned char addr;
    if (y == 1)
        addr = 0x80 + (x - 1);
    else
        addr = 0x80 + 0x40 + (x - 1);
    LCD_WriteCommand(addr);
    while (*str != '\0')
    {
        LCD_WriteData(*str++);
    }
}

// --- 显示数字 (无符号) ---
// 例如 num=123, len=3 -> 显示 "123"
void LCD_ShowNum(unsigned char x, unsigned char y, unsigned int num, unsigned char length)
{
    unsigned char i;
    unsigned char addr;
    if (y == 1)
        addr = 0x80 + (x - 1);
    else
        addr = 0x80 + 0x40 + (x - 1);
    LCD_WriteCommand(addr);
    
    // 简单的递归或循环提取每一位比较繁琐，这里用简单的幂运算逻辑
    // 为了节省代码量，这里假设最大显示5位
    for(i=length; i>0; i--)
    {
        unsigned int power = 1;
        unsigned char j;
        for(j=1; j<i; j++) power *= 10;
        
        LCD_WriteData(num / power % 10 + '0');
    }
}

// --- 显示温度 (XX.X) ---
// 输入 temp_val = 255 代表 25.5
void LCD_ShowFloat(unsigned char x, unsigned char y, int temp_val)
{
    // 如果是负数（DS18B20可能读出负数），可以添加符号处理
    // 这里简化处理正数
    unsigned char addr;
    if (y == 1) addr = 0x80 + (x - 1);
    else addr = 0xC0 + (x - 1);
    LCD_WriteCommand(addr);
    
    LCD_WriteData(temp_val / 100 + '0');      // 十位
    LCD_WriteData(temp_val % 100 / 10 + '0'); // 个位
    LCD_WriteData('.');
    LCD_WriteData(temp_val % 10 + '0');       // 小数位
    LCD_WriteData(0xDF); // 度符号 (°)
    LCD_WriteData('C');
}

// --- 格式化显示时间 (XX:XX:XX) ---
void LCD_ShowTime(unsigned char x, unsigned char y, unsigned char h, unsigned char m, unsigned char s)
{
    unsigned char addr;
    if (y == 1) addr = 0x80 + (x - 1);
    else addr = 0xC0 + (x - 1);
    LCD_WriteCommand(addr);
    
    LCD_WriteData(h / 10 + '0');
    LCD_WriteData(h % 10 + '0');
    LCD_WriteData(':');
    LCD_WriteData(m / 10 + '0');
    LCD_WriteData(m % 10 + '0');
    LCD_WriteData(':');
    LCD_WriteData(s / 10 + '0');
    LCD_WriteData(s % 10 + '0');
}