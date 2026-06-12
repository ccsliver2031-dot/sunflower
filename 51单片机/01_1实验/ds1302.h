#ifndef __DS1302_H__
#define __DS1302_H__

// 外部引用的时间数组，在 main.c 中定义
extern unsigned char System_Time[7]; 

void DS1302_Init(void);
void DS1302_WriteByte(unsigned char Command, unsigned char Data);
unsigned char DS1302_ReadByte(unsigned char Command);
void DS1302_SetTime(void);
void DS1302_ReadTime(void);

#endif