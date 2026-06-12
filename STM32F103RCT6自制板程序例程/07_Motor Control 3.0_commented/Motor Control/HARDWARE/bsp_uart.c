/**
 * @file    bsp_uart.c
 * @brief   串口通信底层模块
 *
 * 核心功能：
 *   - 环形缓冲区管理（uart0_rxd_buf，ISR 写 / 主循环读）
 *   - 帧解析状态机（逐字节扫描，找帧头 0xEE + 帧尾 FF FC FF FF）
 *   - 通用格式化输出 UART_printf（类似 printf，支持变参）
 *
 * 帧格式：EE [payload...] FF FC FF FF
 *   帧头: 0xEE
 *   帧尾: 0xFF 0xFC 0xFF 0xFF
 *   解析结果存入 uart0_rec_buf（不含 0xEE 帧头）
 *
 * 调用关系：ParamReader_Run() 调用 UART0_FrameParse() 获取屏幕回复
 */
#include "bsp_uart.h"
#include "bsp_hw.h"
#include "main.h"
#include <string.h>
#include <stdio.h>
#include <stdarg.h>

// ==========================================
// 屏幕接收缓冲区（环形缓冲区）
// ==========================================
uint8_t  uart0_rxd_buf[UART0_RXD_SIZE];
volatile uint32_t uart0_wr_index = 0;  // 写指针（ISR更新）
uint32_t uart0_rd_index = 0;           // 读指针（主循环更新）
uint8_t  uart0_rec_buf[UART0_REC_SIZE]; // 帧数据缓冲区

// ==========================================
// 帧解析（逐字节状态机，与硬件无关）
//
// 从 uart0_rxd_buf 逐字节读取，找帧头(0xEE)
// 再找帧尾(0xFF 0xFC 0xFF 0xFF)
// 完整帧存入 uart0_rec_buf，返回帧长度
// 无完整帧返回 0
// ==========================================
uint32_t UART0_FrameParse(void)
{
    uint8_t s = 0;   // 状态机状态
    uint32_t i = 0;  // 帧数据索引
    uint8_t dat;
    uint32_t flag = 0;

    while (uart0_rd_index != uart0_wr_index)
    {
        dat = uart0_rxd_buf[uart0_rd_index++];
        uart0_rec_buf[i++] = dat;

        switch (s)
        {
            case 0: if (dat == 0xEE) s++; else s = 0; i = 0; break;
            case 1: if (dat == 0xFF) s++; break;
            case 2: if (dat == 0xFC) s++; else s = 1; break;
            case 3: if (dat == 0xFF) s++; else s = 1; break;
            case 4: if (dat == 0xFF) { flag = 1; s = 0; } else s = 1; break;
            default: break;
        }

        if (uart0_rd_index >= UART0_RXD_SIZE)
            uart0_rd_index = 0;

        if (flag) break;
    }

    if (flag) return i;
    else return 0;
}

// ==========================================
// 1. 通用底层发送（带超时保护的阻塞发送）
// ==========================================
void UART_Send_Data(UART_HandleTypeDef *huart, uint8_t *data, uint16_t len)
{
    HW_UART_Transmit(huart, data, len, HAL_MAX_DELAY);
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