#ifndef __24C02_H__
#define __24C02_H__

// 包含 iic.h 来获取 u8 类型和 IIC 函数 (虽然本文件不直接用 IIC 函数)
#include "iic.h"

// --- AT24C02 函数原型 ---
// (这些就是 eeprom.c 需要的，用于解决 C206/C267 错误)

/**
 * @brief 在AT24CXX指定地址写入一个数据
 * @param addr: 写入数据的目的地址 
 * @param dat: 要写入的数据
 */
void at24c02_write_one_byte(u8 addr, u8 dat);

/**
 * @brief 在AT24CXX指定地址读出一个数据
 * @param addr: 开始读数的地址 
 * @return 读到的数据
 */
u8 at24c02_read_one_byte(u8 addr);

#endif