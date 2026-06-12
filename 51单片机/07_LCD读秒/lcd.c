#include "LCD.h"
#include "os_cfg.h"
#include <intrins.h>

#define LCD_DATA_PORT P0

sbit LCD_RW=P2^5;
sbit LCD_RS=P2^6;
sbit LCD_EN=P2^7;

void LCD_Delay(void)
{
	unsigned char i,j;
	i=2;
	j=239;
	do
	{
		while (--j);
	}
	while(--i);
}

// 计算 X 的 Y 次方 (用于提取数字的每一位)
// 返回值用 unsigned long 是为了防止数字乘大了溢出
unsigned long LCD_Pow(unsigned char X, unsigned char Y) {
    unsigned long Result = 1;
    while (Y--) {
        Result *= X;
    }
    return Result;
}

void LCD_Write_Cmd(unsigned char cmd)
{
	LCD_RS=0;
	LCD_RW=0;
	LCD_DATA_PORT=cmd;
	
	LCD_EN=1;
	_nop_();_nop_();
	LCD_EN=0;
	
	LCD_Delay();
}

void LCD_Write_Data(unsigned char dat)
{
	LCD_RS=1;
	LCD_RW=0;
	LCD_DATA_PORT=dat;
	
	
	LCD_EN=1;
	_nop_();_nop_();
	LCD_EN=0;
	
	LCD_Delay();
}




void LCD_Init(void)
{
		LCD_Delay(); 
    LCD_Delay();
		LCD_Write_Cmd(0x38); 
    LCD_Delay();
		LCD_Write_Cmd(0x38); // 设置16x2显示，5x7点阵，8位数据接口
    LCD_Write_Cmd(0x0C); // 开显示，不显示光标
    LCD_Write_Cmd(0x06); // 字符输入后，光标自动右移
    LCD_Write_Cmd(0x01); // 清屏 (这个指令很慢，必须给足延时)
    LCD_Delay();
}


// 显示字符串
// x: 列 (0~15)
// y: 行 (0~1)
// str: 字符串指针 (如 "Hello")
void LCD_ShowString(unsigned char x, unsigned char y, char *str) {
    // 设置光标位置
    if (y == 0) {
        LCD_Write_Cmd(0x80 + x); // 第一行地址 0x80
    } else {
        LCD_Write_Cmd(0x80 + 0x40 + x); // 第二行地址 0x80 + 0x40
    }
    
    // 循环发送字符，直到遇到结束符 '\0'
    while (*str != '\0') {
        LCD_Write_Data(*str++);
    }
}



// 显示数字
// x: 列 (0~15)
// y: 行 (0~1)
// num: 要显示的数字 (0~65535)
// length: 显示长度 (例如显示 123，length填3)
void LCD_Show_Num(unsigned char x, unsigned char y, unsigned int num, unsigned char length) {
    unsigned char i;
    
    // 设置光标位置
    if (y == 0) {
        LCD_Write_Cmd(0x80 + x);
    } else {
        LCD_Write_Cmd(0x80 + 0x40 + x);
    }
    
    // 提取每一位并显示
    for (i = length; i > 0; i--) {
        // 核心算法：比如 123，i=3时，除以100得到1，模10得到1，加上'0'变成字符'1'
        LCD_Write_Data(num / LCD_Pow(10, i - 1) % 10 + '0');
    }
}