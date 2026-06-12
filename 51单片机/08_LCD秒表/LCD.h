#ifndef __LCD_H__
#define __LCD_H__

//1.任务一：底层接口
//发送指令（清屏，移动光标）
void LCD_Write_Cmd(unsigned char cmd);

//发送数据
void LCD_Write_Data(unsigned char dat);

//2.任务二：初始化	
//初始化
void LCD_Init(void);

//在指定位置显示字符串
void LCD_ShowString	(unsigned char x, unsigned char y, char *str);

//任务三：数字显示
void LCD_Show_Num(unsigned char x, unsigned char y, unsigned int num, unsigned char length);

#endif