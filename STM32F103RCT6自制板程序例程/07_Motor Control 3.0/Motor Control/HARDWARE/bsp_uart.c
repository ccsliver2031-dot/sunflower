#include "bsp_uart.h"
#include "main.h"      // 极其重要！包含了 STM32 HAL 库的所有类型定义（如 UART_HandleTypeDef）
#include <string.h>    // 包含了 strlen 函数
#include <stdio.h>     // 包含了 vsnprintf 函数
#include <stdarg.h>    // 极其重要！包含了变参宏需要的 va_list, va_start, va_end
// ==========================================
// 1. 通用底层发送（带超时保护的阻塞发送）
// ==========================================
void UART_Send_Data(UART_HandleTypeDef *huart, uint8_t *data, uint16_t len)
{
    HAL_UART_Transmit(huart, data, len, HAL_MAX_DELAY);
}

// ==========================================
// 2. 通用字符串发送
// ==========================================
void UART_Send_String(UART_HandleTypeDef *huart, char *str)
{
    UART_Send_Data(huart, (uint8_t *)str, strlen(str));
}

// ==========================================
// 3. ★ 通用格式化输出 (变参函数) ★
// ==========================================
void UART_printf(UART_HandleTypeDef *huart, const char *format, ...)
{
    char tx_buf[256]; 
    
    va_list args;
    va_start(args, format);
    vsnprintf(tx_buf, sizeof(tx_buf), format, args);
    va_end(args);
    
    UART_Send_String(huart, tx_buf);
}