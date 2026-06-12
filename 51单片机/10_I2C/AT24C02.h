#ifndef __AT24C02_H__
#define __AT24C02_H__

// 对外公开的函数声明
void AT24C02_WriteByte(unsigned char WordAddress, unsigned char Data);
unsigned char AT24C02_ReadByte(unsigned char WordAddress);

#endif