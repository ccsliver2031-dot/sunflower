#ifndef __LCD1602_H__
#define __LCD1602_H__

#include "reg51.h"

// === 引脚定义 (基于A2开发板原理图) ===
sbit LCD_RS = P2^6;
sbit LCD_RW = P2^5;
sbit LCD_EN = P2^7;
#define LCD_DATA_PORT P0

// === 函数声明 ===
void LCD_Init(void);
void LCD_Clear(void);

// 基础显示函数
void LCD_ShowChar(unsigned char x, unsigned char y, char dat);
void LCD_ShowString(unsigned char x, unsigned char y, char *str);

// 显示数字 (用于调试或显示坐标等)
// x:列(1-16), y:行(1-2), num:数值, length:显示长度
void LCD_ShowNum(unsigned char x, unsigned char y, unsigned int num, unsigned char length);

// 显示有符号小数 (专门用于温度显示 XX.X)
void LCD_ShowFloat(unsigned char x, unsigned char y, int temp_val);

// 显示时间 (专门用于格式化显示时间 12:30:45)
void LCD_ShowTime(unsigned char x, unsigned char y, unsigned char h, unsigned char m, unsigned char s);

#endif