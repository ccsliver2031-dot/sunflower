#ifndef __BSP_HW_H
#define __BSP_HW_H

#include "main.h"

// ==========================================
// 硬件抽象层 (Hardware Abstraction Layer)
// 
// 所有 STM32 HAL 库调用集中在此文件
// 业务代码（bsp_motor/bsp_hmi/bsp_uart）只调用 HW_xxx() 函数
// 移植到标准库时，只需重写这一个文件
// ==========================================

// ==========================================
// GPIO 操作
// ==========================================
void HW_GPIO_Write(GPIO_TypeDef *port, uint16_t pin, uint8_t state);
uint8_t HW_GPIO_Read(GPIO_TypeDef *port, uint16_t pin);
void HW_GPIO_Toggle(GPIO_TypeDef *port, uint16_t pin);
#define HW_GPIO_HIGH  1
#define HW_GPIO_LOW   0

// ==========================================
// PWM 操作
// ==========================================
void HW_PWM_Start(TIM_HandleTypeDef *htim, uint32_t channel);
void HW_PWM_SetCompare(TIM_HandleTypeDef *htim, uint32_t channel, uint32_t value);
uint32_t HW_PWM_GetCompare(TIM_HandleTypeDef *htim, uint32_t channel);
void HW_PWM_SetARR(TIM_HandleTypeDef *htim, uint32_t arr);

// ==========================================
// 定时器计数器操作
// ==========================================
void HW_Counter_Start(TIM_HandleTypeDef *htim);
uint32_t HW_Counter_Read(TIM_HandleTypeDef *htim);

// ==========================================
// 定时器高级功能
// ==========================================
void HW_TIM_EnableMOE(TIM_HandleTypeDef *htim);
void HW_TIM_GenerateUpdate(TIM_HandleTypeDef *htim);

// ==========================================
// 定时器寄存器直接操作
// ==========================================
void HW_TIM_EnableARPE(TIM_HandleTypeDef *htim);
void HW_TIM_EnableOCPreload(TIM_HandleTypeDef *htim);
void HW_TIM_DisableOCPreload(TIM_HandleTypeDef *htim);

// ==========================================
// UART 操作
// ==========================================
void HW_UART_Transmit(UART_HandleTypeDef *huart, uint8_t *data, uint16_t len, uint32_t timeout);
void HW_UART_Transmit_DMA(UART_HandleTypeDef *huart, uint8_t *data, uint16_t len);
void HW_UART_StartReceiveDMA(UART_HandleTypeDef *huart, uint8_t *buf, uint16_t size);
void HW_DMA_DisableHalfTransferIT(UART_HandleTypeDef *huart);

// ==========================================
// 系统时钟
// ==========================================
uint32_t HW_GetTick(void);

#endif /* __BSP_HW_H */
