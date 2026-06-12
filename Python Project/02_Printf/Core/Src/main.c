/**
 * @file    main.c
 * @brief   STM32F103RCT6 三电机控制 + 双串口通信
 * @details 使用CubeMX生成的HAL库工程
 * 
 * 引脚分配（根据用户电路板）：
 * - 串口屏通信: USART2 -> PA2(TX), PA3(RX)
 * - 从站通信:    USART3 -> PB10(TX), PB11(RX)
 * 
 * 定时器级联（级联定时器方式）：
 * - 电机1: TIM3_CH1(PC6输出) + TIM4_CH1(PC7计数) - 或 TIM3 内部级联
 * - 电机2: TIM2_CH1(PA5输出) + TIM2_CH2(PA6计数) - 同一定时器不同通道
 * - 电机3: TIM1_CH1(PA8输出) + TIM1_CH1N(PA7计数) - 高级定时器互补通道
 */

#include "main.h"
#include "usart.h"
#include "gpio.h"
#include "tim.h"

#include <stdio.h>
#include <string.h>

/* Private defines -----------------------------------------------------------*/
#define RX_BUFFER_SIZE 256

/* Private variables --------------------------------------------------------*/
uint8_t rx_buffer[RX_BUFFER_SIZE];
uint8_t rx_index = 0;
uint8_t rx_complete = 0;

/* Motor state structures */
typedef struct {
    TIM_HandleTypeDef *htim_master;  // 主定时器（发脉冲）
    TIM_HandleTypeDef *htim_slave;   // 从定时器（计数）
    uint32_t channel;                // PWM通道
    uint32_t target_pulses;         // 目标脉冲数
    uint32_t current_pulses;        // 当前计数
    uint8_t running;                // 运行状态
} Motor_t;

/* Function prototypes ------------------------------------------------------*/
void SystemClock_Config(void);
void Motor_Init(Motor_t *motor, TIM_HandleTypeDef *htim_master, 
                TIM_HandleTypeDef *htim_slave, uint32_t channel);
void Motor_Start(Motor_t *motor, uint32_t pulses);
void Motor_Stop(Motor_t *motor);
void HAL_UART_RxCpltCallback(UART_HandleTypeDef *huart);
void Process_Command(uint8_t *cmd);

/* USER CODE BEGIN 0 */

// 全局电机控制结构体
Motor_t motor1;
Motor_t motor2;
Motor_t motor3;

/**
 * @brief  串口发送字符串
 */
void UART_SendString(UART_HandleTypeDef *huart, char *str)
{
    HAL_UART_Transmit(huart, (uint8_t*)str, strlen(str), HAL_MAX_DELAY);
}

/**
 * @brief  串口发送数值（带换行）
 */
void UART_SendNumber(UART_HandleTypeDef *huart, uint32_t num)
{
    char buffer[32];
    sprintf(buffer, "%lu\r\n", num);
    HAL_UART_Transmit(huart, (uint8_t*)buffer, strlen(buffer), HAL_MAX_DELAY);
}

/**
 * @brief  电机初始化
 */
void Motor_Init(Motor_t *motor, TIM_HandleTypeDef *htim_master, 
                TIM_HandleTypeDef *htim_slave, uint32_t channel)
{
    motor->htim_master = htim_master;
    motor->htim_slave = htim_slave;
    motor->channel = channel;
    motor->target_pulses = 0;
    motor->current_pulses = 0;
    motor->running = 0;
}

/**
 * @brief  启动电机（指定脉冲数）
 */
void Motor_Start(Motor_t *motor, uint32_t pulses)
{
    motor->target_pulses = pulses;
    motor->current_pulses = 0;
    motor->running = 1;
    
    // 启动主定时器PWM输出
    HAL_TIM_PWM_Start(motor->htim_master, motor->channel);
    
    // 启动从定时器计数
    HAL_TIM_Base_Start(motor->htim_slave);
}

/**
 * @brief  停止电机
 */
void Motor_Stop(Motor_t *motor)
{
    motor->running = 0;
    
    // 停止PWM输出
    HAL_TIM_PWM_Stop(motor->htim_master, motor->channel);
    
    // 停止计数
    HAL_TIM_Base_Stop(motor->htim_slave);
}

/**
 * @brief  串口接收完成回调函数
 */
void HAL_UART_RxCpltCallback(UART_HandleTypeDef *huart)
{
    if (huart->Instance == USART1)
    {
        rx_buffer[rx_index] = '\0';  // 字符串结束符
        
        // 回显收到的数据
        HAL_UART_Transmit(&huart1, rx_buffer, rx_index, HAL_MAX_DELAY);
        
        rx_complete = 1;
        rx_index = 0;
    }
}

/**
 * @brief  处理串口命令
 * @note   测试协议：
 *         - "M1:PULSE"  : 电机1运行指定脉冲数
 *         - "M2:PULSE"  : 电机2运行指定脉冲数
 *         - "M3:PULSE"  : 电机3运行指定脉冲数
 *         - "M1:STOP"   : 停止电机1
 *         - "TEST"      : 测试命令
 */
void Process_Command(uint8_t *cmd)
{
    char buffer[64];
    
    // 测试命令
    if (strncmp((char*)cmd, "TEST", 4) == 0)
    {
        UART_SendString(&huart1, "OK\r\n");
    }
    // 电机1控制
    else if (strncmp((char*)cmd, "M1:", 3) == 0)
    {
        if (strncmp((char*)cmd + 3, "STOP", 4) == 0)
        {
            Motor_Stop(&motor1);
            UART_SendString(&huart1, "M1 STOP\r\n");
        }
        else
        {
            uint32_t pulses = atoi((char*)cmd + 3);
            Motor_Start(&motor1, pulses);
            sprintf(buffer, "M1 START: %lu\r\n", pulses);
            UART_SendString(&huart1, buffer);
        }
    }
    // 电机2控制
    else if (strncmp((char*)cmd, "M2:", 3) == 0)
    {
        if (strncmp((char*)cmd + 3, "STOP", 4) == 0)
        {
            Motor_Stop(&motor2);
            UART_SendString(&huart1, "M2 STOP\r\n");
        }
        else
        {
            uint32_t pulses = atoi((char*)cmd + 3);
            Motor_Start(&motor2, pulses);
            sprintf(buffer, "M2 START: %lu\r\n", pulses);
            UART_SendString(&huart1, buffer);
        }
    }
    // 电机3控制
    else if (strncmp((char*)cmd, "M3:", 3) == 0)
    {
        if (strncmp((char*)cmd + 3, "STOP", 4) == 0)
        {
            Motor_Stop(&motor3);
            UART_SendString(&huart1, "M3 STOP\r\n");
        }
        else
        {
            uint32_t pulses = atoi((char*)cmd + 3);
            Motor_Start(&motor3, pulses);
            sprintf(buffer, "M3 START: %lu\r\n", pulses);
            UART_SendString(&huart1, buffer);
        }
    }
    // 未知命令
    else
    {
        UART_SendString(&huart1, "UNKNOWN CMD\r\n");
    }
}

/* USER CODE END 0 */

/**
 * @brief  The application entry point.
 * @retval int
 */
int main(void)
{
    /* MCU Configuration--------------------------------------------------------*/
    HAL_Init();
    SystemClock_Config();
    
    /* Initialize all configured peripherals */
    MX_GPIO_Init();
    MX_USART1_Init();  // 串口屏通信
    MX_USART2_Init();  // 从站通信
    
    /* USER CODE BEGIN 2 */
    
    // 串口1欢迎信息
    UART_SendString(&huart1, "\r\n=== STM32F103RCT6 Test ===\r\n");
    UART_SendString(&huart1, "Commands:\r\n");
    UART_SendString(&huart1, "  TEST      - Test connection\r\n");
    UART_SendString(&huart1, "  M1:1000   - Motor1 run 1000 pulses\r\n");
    UART_SendString(&huart1, "  M1:STOP   - Motor1 stop\r\n");
    UART_SendString(&huart1, "  M2:xxx / M3:xxx - Same format\r\n");
    UART_SendString(&huart1, "===========================\r\n");
    
    // 初始化电机控制结构体（定时器配置需在CubeMX中完成）
    // Motor_Init(&motor1, &htim1, &htim2, TIM_CHANNEL_1);
    // Motor_Init(&motor2, &htim3, &htim4, TIM_CHANNEL_1);
    // Motor_Init(&motor3, &htim8, &htim5, TIM_CHANNEL_1);
    
    // 启动串口1中断接收
    HAL_UART_Receive_IT(&huart1, rx_buffer, 1);
    
    /* USER CODE END 2 */

    /* Infinite loop */
    while (1)
    {
        /* USER CODE BEGIN 3 */
        
        // 处理接收到的命令
        if (rx_complete)
        {
            Process_Command(rx_buffer);
            rx_complete = 0;
            // 重新启动接收
            HAL_UART_Receive_IT(&huart1, rx_buffer, 1);
        }
        
        // 可以在这里添加其他任务
        
        /* USER CODE END 3 */
    }
}

/**
 * @brief  System Clock Configuration
 * @param  None
 * @retval None
 */
void SystemClock_Config(void)
{
    RCC_OscInitTypeDef RCC_OscInitStruct = {0};
    RCC_ClkInitTypeDef RCC_ClkInitStruct = {0};

    /** Initializes the RCC Oscillators according to the specified parameters
     * in the RCC_OscInitTypeDef structure.
     */
    RCC_OscInitStruct.OscillatorType = RCC_OSCILLATORTYPE_HSE;
    RCC_OscInitStruct.HSEState = RCC_HSE_ON;
    RCC_OscInitStruct.HSEPredivValue = RCC_HSE_PREDIV_DIV1;
    RCC_OscInitStruct.HSIState = RCC_HSI_ON;
    RCC_OscInitStruct.PLL.PLLState = RCC_PLL_ON;
    RCC_OscInitStruct.PLL.PLLSource = RCC_PLLSOURCE_HSE;
    RCC_OscInitStruct.PLL.PLLMUL = RCC_PLL_MUL9;  // 72MHz
    if (HAL_RCC_OscConfig(&RCC_OscInitStruct) != HAL_OK)
    {
        Error_Handler();
    }

    /** Initializes the CPU, AHB and APB buses clocks */
    RCC_ClkInitStruct.ClockType = RCC_CLOCKTYPE_HCLK | RCC_CLOCKTYPE_SYSCLK
                                  | RCC_CLOCKTYPE_PCLK1 | RCC_CLOCKTYPE_PCLK2;
    RCC_ClkInitStruct.SYSCLKSource = RCC_SYSCLKSOURCE_PLLCLK;
    RCC_ClkInitStruct.AHBCLKDivider = RCC_SYSCLK_DIV1;
    RCC_ClkInitStruct.APB1CLKDivider = RCC_HCLK_DIV2;  // APB1 = 36MHz
    RCC_ClkInitStruct.APB2CLKDivider = RCC_HCLK_DIV1;  // APB2 = 72MHz
    
    if (HAL_RCC_ClockConfig(&RCC_ClkInitStruct, FLASH_LATENCY_2) != HAL_OK)
    {
        Error_Handler();
    }
}

/**
 * @brief  This function is executed in case of error occurrence.
 * @retval None
 */
void Error_Handler(void)
{
    __disable_irq();
    while (1)
    {
        // 可以添加LED闪烁指示错误
    }
}

#ifdef USE_FULL_ASSERT
void assert_failed(uint8_t *file, uint32_t line)
{
    // User can add his own implementation to report the file name and line number
}
#endif /* USE_FULL_ASSERT */
