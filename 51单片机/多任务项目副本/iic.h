#ifndef __IIC_H__
#define __IIC_H__

// --- 基本类型定义 ---
// 你的其他 C 文件 (如 24c02.c) 依赖 "u8"
// 如果你已经在 "config.h" 中定义了 u8，则可以注释掉下面这行
typedef unsigned char u8;


// --- 依赖的头文件 ---
// 假设你的 sbit 定义和延时函数在 config.h 中
// 如果不在，你需要在这里包含正确的文件或直接定义
#include "config.h" 
// 示例:
// sbit IIC_SCL = P1^0;
// sbit IIC_SDA = P1^1;
// void delay_10us(u8 t);
// void delay_ms(u8 t);


// --- IIC 函数原型 ---
void iic_start(void);
void iic_stop(void);
void iic_ack(void);
void iic_nack(void);
u8   iic_wait_ack(void);
void iic_write_byte(u8 dat);
u8   iic_read_byte(u8 ack);

#endif