#ifndef __DS1302_H__
#define __DS1302_H__

#include "reg51.h"

// === 引脚定义 (请根据你的开发板原理图确认) ===
sbit DS1302_IO   = P3^4;  // 数据线
sbit DS1302_CE   = P3^5;  // 复位/片选线 (RST)
sbit DS1302_SCLK = P3^6;  // 时钟线

// === 寄存器定义 ===
#define DS1302_SEC		0x80
#define DS1302_MIN		0x82
#define DS1302_HOUR		0x84
#define DS1302_DATE		0x86
#define DS1302_MONTH	0x88
#define DS1302_DAY		0x8A
#define DS1302_YEAR		0x8C
#define DS1302_WP		0x8E // 写保护

// === 函数声明 ===
void DS1302_Init(void);
void DS1302_WriteByte(unsigned char command, unsigned char dat);
unsigned char DS1302_ReadByte(unsigned char command);

// 核心读写函数：直接操作十进制时间数组
// time_buf 格式: [秒, 分, 时, 日, 月, 周, 年]
void DS1302_SetTime(unsigned char *time_buf); 
void DS1302_ReadTime(unsigned char *time_buf);

#endif