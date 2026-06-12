#ifndef __BSP_UART_H
#define __BSP_UART_H

#include "main.h"  // 必须包含，否则不认识 UART_HandleTypeDef

// 外部调用的函数声明
void UART_Send_Data(UART_HandleTypeDef *huart, uint8_t *data, uint16_t len);
void UART_Send_String(UART_HandleTypeDef *huart, char *str);
void UART_printf(UART_HandleTypeDef *huart, const char *format, ...);

#endif /* __BSP_UART_H */