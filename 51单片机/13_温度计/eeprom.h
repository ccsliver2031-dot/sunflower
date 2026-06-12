#ifndef __EEPROM_H__
#define __EEPROM_H__

#include "reg51.h"

// === I2C 引脚定义 (请根据 A2 原理图确认) ===
sbit I2C_SCL = P2^1;
sbit I2C_SDA = P2^0;

// === 存储地址规划 ===
#define ADDR_TEMP_LIMIT_H  0x00  // 温度阈值高位
#define ADDR_TEMP_LIMIT_L  0x01  // 温度阈值低位
#define ADDR_ALARM_H       0x02  // 闹钟时
#define ADDR_ALARM_M       0x03  // 闹钟分

// 报警记录存储区 (0x10 起始)
// 记录格式: [0]年 [1]月 [2]日 [3]时 [4]分 [5]秒 [6]温度H [7]温度L
#define ADDR_LOG_BASE      0x10  

// === 函数声明 ===
void I2C_Init(void);
void AT24C02_WriteByte(unsigned char addr, unsigned char dat);
unsigned char AT24C02_ReadByte(unsigned char addr);

// 高级封装函数
void System_Load_Settings(void); // 上电读取设置
void System_Save_Settings(void); // 掉电/切换模式保存
void System_Record_Alarm(unsigned char *time_data, int temp_val); // 记录报警信息
void System_Read_Log(unsigned char *log_buffer, int *log_temp);   // 读取报警记录

#endif