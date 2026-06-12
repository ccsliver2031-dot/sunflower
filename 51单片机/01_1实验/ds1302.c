#include <reg52.h>
#include "ds1302.h"

// 根据原理图定义引脚 
sbit DS1302_CE = P3^5; // RST
sbit DS1302_IO = P3^4; // DATA
sbit DS1302_CK = P3^6; // SCLK

// 寄存器写入指令
#define DS1302_WP       0x8E
#define DS1302_SECOND   0x80
#define DS1302_MINUTE   0x82
#define DS1302_HOUR     0x84
#define DS1302_DATE     0x86
#define DS1302_MONTH    0x88
#define DS1302_DAY      0x8A
#define DS1302_YEAR     0x8C

// 这里的 System_Time 对应 main.c 中的全局变量
// 顺序: 秒, 分, 时, 日, 月, 星期, 年
// 默认初始时间: 2025-11-29 12:00:00 Sat
unsigned char Init_Time[] = {0x00, 0x00, 0x12, 0x29, 0x11, 0x06, 0x25};

void DS1302_Init(void)
{
	DS1302_CE = 0;
	DS1302_CK = 0;
}

void DS1302_WriteByte(unsigned char Command, unsigned char Data)
{
	unsigned char i;
	DS1302_CE = 1;
	
	// 发送命令
	for(i=0; i<8; i++)
	{
		DS1302_IO = Command & (0x01<<i);
		DS1302_CK = 1;
		DS1302_CK = 0;
	}
	// 发送数据
	for(i=0; i<8; i++)
	{
		DS1302_IO = Data & (0x01<<i);
		DS1302_CK = 1;
		DS1302_CK = 0;
	}
	DS1302_CE = 0;
}

unsigned char DS1302_ReadByte(unsigned char Command)
{
	unsigned char i, Data = 0x00;
	Command |= 0x01; // 读指令是写指令+1
	DS1302_CE = 1;
	
	// 发送命令
	for(i=0; i<8; i++)
	{
		DS1302_IO = Command & (0x01<<i);
		DS1302_CK = 0;
		DS1302_CK = 1;
	}
	
	// 读取数据
    DS1302_CK = 0; // 这里的时序非常关键，读数据前要拉低
	for(i=0; i<8; i++)
	{
		if(DS1302_IO) { Data |= (0x01<<i); }
		DS1302_CK = 1;
		DS1302_CK = 0;
	}
	DS1302_CE = 0;
	DS1302_IO = 0; // 释放总线
	return Data;
}

// 设定时间 (BCD码转换)
void DS1302_SetTime(void)
{
	DS1302_WriteByte(DS1302_WP, 0x00); // 关闭写保护
	DS1302_WriteByte(DS1302_YEAR, Init_Time[6]);
	DS1302_WriteByte(DS1302_MONTH, Init_Time[4]);
	DS1302_WriteByte(DS1302_DATE, Init_Time[3]);
	DS1302_WriteByte(DS1302_HOUR, Init_Time[2]);
	DS1302_WriteByte(DS1302_MINUTE, Init_Time[1]);
	DS1302_WriteByte(DS1302_SECOND, Init_Time[0]);
	DS1302_WriteByte(DS1302_DAY, Init_Time[5]);
	DS1302_WriteByte(DS1302_WP, 0x80); // 打开写保护
}

// 读取时间并存入 System_Time 全局数组
void DS1302_ReadTime(void)
{
	unsigned char Temp;
    
    // 读取年
	Temp = DS1302_ReadByte(DS1302_YEAR);
	System_Time[6] = (Temp/16)*10 + Temp%16;
    
    // 读取月
	Temp = DS1302_ReadByte(DS1302_MONTH);
	System_Time[4] = (Temp/16)*10 + Temp%16;
    
    // 读取日
	Temp = DS1302_ReadByte(DS1302_DATE);
	System_Time[3] = (Temp/16)*10 + Temp%16;
    
    // 读取时
	Temp = DS1302_ReadByte(DS1302_HOUR);
	System_Time[2] = (Temp/16)*10 + Temp%16;
    
    // 读取分
	Temp = DS1302_ReadByte(DS1302_MINUTE);
	System_Time[1] = (Temp/16)*10 + Temp%16;
    
    // 读取秒
	Temp = DS1302_ReadByte(DS1302_SECOND);
	System_Time[0] = (Temp/16)*10 + Temp%16;
}