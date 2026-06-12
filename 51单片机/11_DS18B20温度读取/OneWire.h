#ifndef __ONEWIRE_H__
#define __ONEWIRE_H__

// 对外声明的函数
unsigned char OneWire_Init(void);
void OneWire_SendByte(unsigned char dat);
unsigned char OneWire_ReadByte(void);

#endif