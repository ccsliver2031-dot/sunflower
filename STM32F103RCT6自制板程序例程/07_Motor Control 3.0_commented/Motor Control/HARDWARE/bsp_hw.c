/**
 * @file    bsp_hw.c
 * @brief   硬件抽象层（HAL）实现
 *
 * 设计目的：
 *   所有 STM32 HAL 库调用集中在此文件。
 *   业务代码（bsp_motor / bsp_hmi / bsp_uart）只调用 HW_xxx() 函数。
 *   移植到标准库时，只需重写这一个文件，业务层无需改动。
 */
#include "bsp_hw.h"

// ==========================================
// 硬件抽象层 实现
//
// 这是唯一需要修改的文件（移植到标准库时）
// ==========================================

// ==========================================
// GPIO 操作
// ==========================================
void HW_GPIO_Write(GPIO_TypeDef *port, uint16_t pin, uint8_t state)
{
    if (state)
        HAL_GPIO_WritePin(port, pin, GPIO_PIN_SET);
    else
        HAL_GPIO_WritePin(port, pin, GPIO_PIN_RESET);
}

void HW_GPIO_Toggle(GPIO_TypeDef *port, uint16_t pin)
{
    HAL_GPIO_TogglePin(port, pin);
}

uint8_t HW_GPIO_Read(GPIO_TypeDef *port, uint16_t pin)
{
    return (HAL_GPIO_ReadPin(port, pin) == GPIO_PIN_SET) ? 1 : 0;
}

// ==========================================
// PWM 操作
// ==========================================
void HW_PWM_Start(TIM_HandleTypeDef *htim, uint32_t channel)
{
    HAL_TIM_PWM_Start(htim, channel);
}

void HW_PWM_SetCompare(TIM_HandleTypeDef *htim, uint32_t channel, uint32_t value)
{
    __HAL_TIM_SET_COMPARE(htim, channel, value);
}

uint32_t HW_PWM_GetCompare(TIM_HandleTypeDef *htim, uint32_t channel)
{
    return __HAL_TIM_GET_COMPARE(htim, channel);
}

void HW_PWM_SetARR(TIM_HandleTypeDef *htim, uint32_t arr)
{
    __HAL_TIM_SET_AUTORELOAD(htim, arr);
}

// ==========================================
// 定时器计数器操作
// ==========================================
void HW_Counter_Start(TIM_HandleTypeDef *htim)
{
    HAL_TIM_Base_Start(htim);
}

uint32_t HW_Counter_Read(TIM_HandleTypeDef *htim)
{
    return __HAL_TIM_GET_COUNTER(htim);
}

// ==========================================
// 定时器高级功能
// ==========================================
void HW_TIM_EnableMOE(TIM_HandleTypeDef *htim)
{
    __HAL_TIM_MOE_ENABLE(htim);
}

void HW_TIM_GenerateUpdate(TIM_HandleTypeDef *htim)
{
    HAL_TIM_GenerateEvent(htim, TIM_EVENTSOURCE_UPDATE);
}

// ==========================================
// 定时器寄存器直接操作
// ==========================================
void HW_TIM_EnableARPE(TIM_HandleTypeDef *htim)
{
    htim->Instance->CR1 |= TIM_CR1_ARPE;
}

void HW_TIM_EnableOCPreload(TIM_HandleTypeDef *htim)
{
    htim->Instance->CCMR1 |= TIM_CCMR1_OC1PE;
}

void HW_TIM_DisableOCPreload(TIM_HandleTypeDef *htim)
{
    htim->Instance->CCMR1 &= ~TIM_CCMR1_OC1PE;
}

// ==========================================
// UART 操作
// ==========================================
void HW_UART_Transmit(UART_HandleTypeDef *huart, uint8_t *data, uint16_t len, uint32_t timeout)
{
    HAL_UART_Transmit(huart, data, len, timeout);
}

void HW_UART_Transmit_DMA(UART_HandleTypeDef *huart, uint8_t *data, uint16_t len)
{
    HAL_UART_Transmit_DMA(huart, data, len);
}

void HW_UART_StartReceiveDMA(UART_HandleTypeDef *huart, uint8_t *buf, uint16_t size)
{
    HAL_UARTEx_ReceiveToIdle_DMA(huart, buf, size);
}

void HW_DMA_DisableHalfTransferIT(UART_HandleTypeDef *huart)
{
    __HAL_DMA_DISABLE_IT(huart->hdmarx, DMA_IT_HT);
}

// ==========================================
// 系统时钟
// ==========================================
uint32_t HW_GetTick(void)
{
    return HAL_GetTick();
}
