#ifndef __DS1302_H
#define __DS1302_H

// --- 公开的时间数组 (应用程序需要读写它) ---
extern char DS1302_Time[];

// --- 公开的函数原型 ---
void DS1302_Init(void);
void DS1302_SetTime(void);
void DS1302_ReadTime(void);

#endif