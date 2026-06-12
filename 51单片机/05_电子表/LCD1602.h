#ifndef __LCD1602_H
#define __LCD1602_H

// --- 公开的函数原型 ---
void LCD_Init(void);
void LCD_ShowString(unsigned char Line,unsigned char Column,char *String);
void LCD_ShowNum(unsigned char Line,unsigned char Column,unsigned int Number,unsigned char Length);

#endif