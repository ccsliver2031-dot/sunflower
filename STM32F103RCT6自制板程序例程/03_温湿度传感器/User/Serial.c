#include "stm32f10x.h"
#include <stdio.h>

// 串口初始化函数 (波特率 9600)
void Serial_Init(void)
{
    // 1. 开启时钟：USART1 和 GPIOA
    RCC_APB2PeriphClockCmd(RCC_APB2Periph_USART1, ENABLE);
    RCC_APB2PeriphClockCmd(RCC_APB2Periph_GPIOA, ENABLE);

    // 2. 配置 GPIO
    GPIO_InitTypeDef GPIO_InitStructure;
    // PA9 (TX) -> 复用推挽输出
    GPIO_InitStructure.GPIO_Mode = GPIO_Mode_AF_PP;
    GPIO_InitStructure.GPIO_Pin = GPIO_Pin_9;
    GPIO_InitStructure.GPIO_Speed = GPIO_Speed_50MHz;
    GPIO_Init(GPIOA, &GPIO_InitStructure);
    // PA10 (RX) -> 浮空输入
    GPIO_InitStructure.GPIO_Mode = GPIO_Mode_IN_FLOATING;
    GPIO_InitStructure.GPIO_Pin = GPIO_Pin_10;
    GPIO_Init(GPIOA, &GPIO_InitStructure);

    // 3. 配置 USART1
    USART_InitTypeDef USART_InitStructure;
    USART_InitStructure.USART_BaudRate = 9600; // 波特率
    USART_InitStructure.USART_HardwareFlowControl = USART_HardwareFlowControl_None;
    USART_InitStructure.USART_Mode = USART_Mode_Tx | USART_Mode_Rx;
    USART_InitStructure.USART_Parity = USART_Parity_No;
    USART_InitStructure.USART_StopBits = USART_StopBits_1;
    USART_InitStructure.USART_WordLength = USART_WordLength_8b;
    USART_Init(USART1, &USART_InitStructure);

    // 4. 开启串口
    USART_Cmd(USART1, ENABLE);
}

// 重定向 printf 到串口 (必要！)
// 记得勾选 Keil 的 Target -> Use MicroLIB，否则 printf 会卡死
int fputc(int ch, FILE *f)
{
    USART_SendData(USART1, (uint8_t) ch);
    // 等待发送完毕
    while (USART_GetFlagStatus(USART1, USART_FLAG_TC) == RESET);
    return ch;
}