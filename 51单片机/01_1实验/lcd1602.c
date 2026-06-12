#include <reg52.h>
#include "lcd1602.h"

// 根据原理图定义引脚 
sbit LCD_RS = P2^6;
sbit LCD_RW = P2^5;
sbit LCD_EN = P2^7;
#define LCD_DataPort P0

// 简单的延时函数，适配LCD时序
void LCD_Delay()
{
	unsigned char i, j;
	i = 2; j = 239;
	do { while (--j); } while (--i);
}

void LCD_WriteCommand(unsigned char Command)
{
	LCD_RS = 0;
	LCD_RW = 0;
	LCD_DataPort = Command;
	LCD_EN = 1;
	LCD_Delay();
	LCD_EN = 0;
	LCD_Delay();
}

void LCD_WriteData(unsigned char Data)
{
	LCD_RS = 1;
	LCD_RW = 0;
	LCD_DataPort = Data;
	LCD_EN = 1;
	LCD_Delay();
	LCD_EN = 0;
	LCD_Delay();
}

void LCD_Init(void)
{
	LCD_WriteCommand(0x38); // 八位数据接口，两行显示，5x7点阵
	LCD_WriteCommand(0x0C); // 显示开，光标关，闪烁关
	LCD_WriteCommand(0x06); // 数据读写操作后，光标自动加一，画面不动
	LCD_WriteCommand(0x01); // 光标复位，清屏
}

// 设置光标位置
void LCD_SetCursor(unsigned char Line, unsigned char Column)
{
	if(Line == 1) LCD_WriteCommand(0x80 | (Column - 1));
	else LCD_WriteCommand(0x80 | (Column - 1) + 0x40);
}

void LCD_ShowChar(unsigned char Line, unsigned char Column, char Char)
{
	LCD_SetCursor(Line, Column);
	LCD_WriteData(Char);
}

void LCD_ShowString(unsigned char Line, unsigned char Column, char *String)
{
	unsigned char i;
	LCD_SetCursor(Line, Column);
	for(i=0; String[i]!='\0'; i++)
	{
		LCD_WriteData(String[i]);
	}
}

// 简单的次方函数
int LCD_Pow(int X, int Y)
{
	unsigned char i;
	int Result = 1;
	for(i=0; i<Y; i++) Result *= X;
	return Result;
}

void LCD_ShowNum(unsigned char Line, unsigned char Column, unsigned int Number, unsigned char Length)
{
	unsigned char i;
	LCD_SetCursor(Line, Column);
	for(i=Length; i>0; i--)
	{
		LCD_WriteData(Number / LCD_Pow(10, i-1) % 10 + '0');
	}
}

void LCD_ShowFloat(unsigned char Line, unsigned char Column, float Number)
{
    unsigned int IntegerPart;
    unsigned int DecimalPart;
    
    // 简单的正数处理，如果需要负数需额外判断
    IntegerPart = (unsigned int)Number;
    DecimalPart = (unsigned int)((Number - IntegerPart) * 10); // 只显示1位小数
    
    // 显示整数部分 (假设最多3位)
    LCD_SetCursor(Line, Column);
    LCD_ShowNum(Line, Column, IntegerPart, 2); 
    
    // 显示小数点
    LCD_WriteData('.');
    
    // 显示小数部分
    LCD_WriteData(DecimalPart + '0');
}