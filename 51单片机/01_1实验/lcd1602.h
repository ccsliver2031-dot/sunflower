#ifndef __LCD1602_H__
#define __LCD1602_H__

// 初始化LCD
void LCD_Init(void);
// 显示字符
void LCD_ShowChar(unsigned char Line, unsigned char Column, char Char);
// 显示字符串
void LCD_ShowString(unsigned char Line, unsigned char Column, char *String);
// 显示数字 (无符号)
void LCD_ShowNum(unsigned char Line, unsigned char Column, unsigned int Number, unsigned char Length);
// 显示有符号数字
void LCD_ShowSignedNum(unsigned char Line, unsigned char Column, int Number, unsigned char Length);
// 显示浮点数 (适配你的主函数)
void LCD_ShowFloat(unsigned char Line, unsigned char Column, float Number);
// 写指令 (供内部或高级使用)
void LCD_WriteCommand(unsigned char Command);

#endif