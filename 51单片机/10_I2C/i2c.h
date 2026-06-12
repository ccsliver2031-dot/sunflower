#ifndef __I2C_H__
#define __I2C_H__

// 对外公开的函数声明
void I2C_Start();
void I2C_Stop();
void I2C_SendByte(unsigned char Byte);
unsigned char I2C_ReadByte();
unsigned char I2C_WaitAck();
void I2C_SendAck(unsigned char ack);

#endif