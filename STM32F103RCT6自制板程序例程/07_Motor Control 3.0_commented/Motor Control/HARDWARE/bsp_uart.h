/**
 * @file    bsp_uart.h
 * @brief   串口通信底层模块 - 头文件
 *
 * 定义内容：
 *   - 环形缓冲区（uart0_rxd_buf，200 字节）
 *   - 帧数据缓冲区（uart0_rec_buf，64 字节）
 *   - 帧解析函数 UART0_FrameParse()
 *   - 通用串口发送函数
 */
#ifndef __BSP_UART_H
#define __BSP_UART_H

#include "main.h"

// ==========================================
// 屏幕接收缓冲区（老师方案：环形缓冲区）
// ==========================================
#define UART0_RXD_SIZE  200
extern uint8_t  uart0_rxd_buf[UART0_RXD_SIZE];
extern volatile uint32_t uart0_wr_index;
extern uint32_t uart0_rd_index;

// 外部调用的函数声明
void UART_Send_Data(UART_HandleTypeDef *huart, uint8_t *data, uint16_t len);
void UART_Send_String(UART_HandleTypeDef *huart, char *str);
void UART_printf(UART_HandleTypeDef *huart, const char *format, ...);

// 帧解析（老师方案：逐字节状态机，与硬件无关）
// 返回值：>0 完整帧长度（数据在 uart0_rec_buf），0 无完整帧
#define UART0_REC_SIZE  64
extern uint8_t  uart0_rec_buf[UART0_REC_SIZE];
uint32_t UART0_FrameParse(void);

#endif /* __BSP_UART_H */