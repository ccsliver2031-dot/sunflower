#ifndef __UART_H__
#define __UART_H__

// 对外声明的函数
void UART_Init();
void UART_SendByte(unsigned char Byte);
void UART_SendString(char *String);
void UART_SendNumber(unsigned int Number, unsigned char Length);

#endif