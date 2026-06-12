/* USER CODE BEGIN Header */
/**
  ******************************************************************************
  * @file           : main.c
  * @brief          : Main program body
  ******************************************************************************
  * @attention
  *
  * Copyright (c) 2026 STMicroelectronics.
  * All rights reserved.
  *
  * This software is licensed under terms that can be found in the LICENSE file
  * in the root directory of this software component.
  * If no LICENSE file comes with this software, it is provided AS-IS.
  *
  ******************************************************************************
  */
/* USER CODE END Header */
/* Includes ------------------------------------------------------------------*/
#include "main.h"
#include "dma.h"
#include "tim.h"
#include "usart.h"
#include "gpio.h"

/* Private includes ----------------------------------------------------------*/
/* USER CODE BEGIN Includes */
#include "os_cfg.h"  
#include "bsp_hmi.h"
#include "bsp_uart.h"
#include "bsp_motor.h"
#include "bsp_hw.h"
#include "bsp_gpio.h"
/* USER CODE END Includes */

/* Private typedef -----------------------------------------------------------*/
/* USER CODE BEGIN PTD */

/* USER CODE END PTD */

/* Private define ------------------------------------------------------------*/
/* USER CODE BEGIN PD */

/* USER CODE END PD */

/* Private macro -------------------------------------------------------------*/
/* USER CODE BEGIN PM */

/* USER CODE END PM */

/* Private variables ---------------------------------------------------------*/

/* USER CODE BEGIN PV */
// ==========================================
// 任务函数声明
// ==========================================
void task0_motor_gpio(void);    // 1ms:   电机驱动 + GPIO扫描
void task1_device_10ms(void);   // 10ms:  HMI 状态机管理
void task2_device_20ms(void);   // 20ms:  设备运行过程控制（预留）
void task3_display(void);       // 50ms:  屏幕数据刷新
void task4_device_100ms(void);  // 100ms: 设备运行过程控制（预留）
void task5_led(void);           // 1000ms: LED 心跳指示灯

// ==========================================
// 任务调度数组（优先级由下标决定，越小越优先）
//
// 调度原理：
//   SysTick 每 1ms 中断 → os_tick() 将 task_delay[] 各项减 1
//   主循环轮询 task[]，task_delay[i]==0 时执行对应任务
//   每次只执行一个任务后 break，重新从头轮询
//
// 时间基准：SysTick = 1ms（HAL_Init 配置）
// ==========================================

// 任务数组：[0]=1ms [1]=10ms [2]=20ms [3]=50ms [4]=100ms [5]=1000ms
void (*task[MAX_TASK])(void) = {
    task0_motor_gpio,
    task1_device_10ms,
    task2_device_20ms,
    task3_display,
    task4_device_100ms,
    task5_led
};
/* USER CODE END PV */

/* Private function prototypes -----------------------------------------------*/
void SystemClock_Config(void);
/* USER CODE BEGIN PFP */

/* USER CODE END PFP */

/* Private user code ---------------------------------------------------------*/
/* USER CODE BEGIN 0 */


/* USER CODE END 0 */

/**
  * @brief  The application entry point.
  * @retval int
  */
int main(void)
{

  /* USER CODE BEGIN 1 */

  /* USER CODE END 1 */

  /* MCU Configuration--------------------------------------------------------*/

  /* Reset of all peripherals, Initializes the Flash interface and the Systick. */
  HAL_Init();

  /* USER CODE BEGIN Init */

  /* USER CODE END Init */

  /* Configure the system clock */
  SystemClock_Config();

  /* USER CODE BEGIN SysInit */

  /* USER CODE END SysInit */

  /* Initialize all configured peripherals */
  MX_GPIO_Init();
  MX_DMA_Init();
  MX_TIM1_Init();
  MX_TIM2_Init();
  MX_TIM3_Init();
  MX_TIM4_Init();
  MX_TIM5_Init();
  MX_TIM8_Init();
  MX_UART4_Init();
  MX_USART1_UART_Init();
  MX_UART5_Init();
  MX_USART2_UART_Init();
  /* USER CODE BEGIN 2 */
  os_init();
  HMI_Init();
  Motor_Init();
  GPIO_Scan_Init();
  UART_printf(&huart1, "System Start!\r\n");

  /* USER CODE END 2 */

  /* Infinite loop */
  /* USER CODE BEGIN WHILE */
  while (1)
  {
    /* USER CODE END WHILE */

    /* USER CODE BEGIN 3 */
		
		uint8_t i;
      // OS 的核心调度引擎：轮询任务数组
      for(i = 0; i < MAX_TASK; i++) 
      {
          // 如果指针不为空，且延时时间到了，就执行它
          if (task[i] != 0 && task_delay[i] == 0) 
          {
              run(task[i]); 
              break; // 执行完一个任务后 break，重新从头轮询，保证高优先级任务先执行
          }
      }
  }
  /* USER CODE END 3 */
}

/**
  * @brief System Clock Configuration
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
  RCC_OscInitStruct.PLL.PLLMUL = RCC_PLL_MUL9;
  if (HAL_RCC_OscConfig(&RCC_OscInitStruct) != HAL_OK)
  {
    Error_Handler();
  }

  /** Initializes the CPU, AHB and APB buses clocks
  */
  RCC_ClkInitStruct.ClockType = RCC_CLOCKTYPE_HCLK|RCC_CLOCKTYPE_SYSCLK
                              |RCC_CLOCKTYPE_PCLK1|RCC_CLOCKTYPE_PCLK2;
  RCC_ClkInitStruct.SYSCLKSource = RCC_SYSCLKSOURCE_PLLCLK;
  RCC_ClkInitStruct.AHBCLKDivider = RCC_SYSCLK_DIV1;
  RCC_ClkInitStruct.APB1CLKDivider = RCC_HCLK_DIV2;
  RCC_ClkInitStruct.APB2CLKDivider = RCC_HCLK_DIV1;

  if (HAL_RCC_ClockConfig(&RCC_ClkInitStruct, FLASH_LATENCY_2) != HAL_OK)
  {
    Error_Handler();
  }
}

/* USER CODE BEGIN 4 */

// ==========================================
// 性能测试引脚定义（已在CubeMX配置）
// ==========================================
// PB3 -> task0_motor (原PB4，改为PB3释放给UART2 485方向)
// PB7 -> task1_hmi
// PB8 -> task2_display
// PB9 -> task3_heartbeat
// 用示波器测量高电平宽度 = 任务执行时间

// ==========================================
// 任务0：1ms — 电机驱动 + GPIO扫描 + 屏幕指令解析
// 实时性最高的任务
// ==========================================
void task0_motor_gpio(void)
{
    // HW_GPIO_Write(GPIOB, GPIO_PIN_3, HW_GPIO_HIGH);  // 临时禁用，PB3给task4测HMI

    // 1. 电机驱动（梯形曲线运算）
    Motor_Task();

    // 2. GPIO输入输出扫描
    GPIO_Scan();  // 读取X0-X9 → X_RAM[], Y_RAM[] → 写出Y0-Y5

    // 3. 屏幕指令解析（待实现）
    // Task_Screen_Cmd();  // 从 uart0_rxd_buf 解析帧，执行指令

    // HW_GPIO_Write(GPIOB, GPIO_PIN_3, HW_GPIO_LOW);
    task_delay[0] = 1;  // 1ms
}

// ==========================================
// 任务1：10ms — 设备运行过程控制
// ==========================================
void task1_device_10ms(void)
{
    HW_GPIO_Write(GPIOB, GPIO_PIN_7, HW_GPIO_HIGH);

    // HMI状态机管理（参数读取、指令处理）
    Task_HMI_Manager();

    HW_GPIO_Write(GPIOB, GPIO_PIN_7, HW_GPIO_LOW);
    task_delay[1] = 10;  // 10ms
}

// ==========================================
// 任务2：20ms — 设备运行过程控制（预留）
// ==========================================
void task2_device_20ms(void)
{
    HW_GPIO_Write(GPIOB, GPIO_PIN_8, HW_GPIO_HIGH);

    // 预留：设备运行过程控制逻辑
    HW_GPIO_Write(GPIOB, GPIO_PIN_8, HW_GPIO_LOW);
    task_delay[2] = 20;  // 20ms
}

// ==========================================
// 任务3：50ms — 屏幕刷新
// ==========================================
void task3_display(void)
{
    // 主页数据刷新（电机速度、脉冲）
    HMI_Update_Speed(0, 9,  Motor_GetSpeed(0));
    HMI_Update_Pulse(0, 10, Motor_GetPulses(0));
    HMI_Update_Speed(0, 11, Motor_GetSpeed(1));
    HMI_Update_Speed(0, 12, Motor_GetSpeed(2));
    HMI_Update_Pulse(0, 13, Motor_GetPulses(1));
    HMI_Update_Pulse(0, 14, Motor_GetPulses(2));
    task_delay[3] = 50;  // 50ms
}

// ==========================================
// 任务4：100ms — 测试 HMI_Update_Speed 执行时间
// ==========================================
void task4_device_100ms(void)
{
    task_delay[4] = 100;  // 100ms

    // 测试 HMI_Update_Speed 执行时间（示波器测 PB3 高电平）
    HW_GPIO_Write(GPIOB, GPIO_PIN_3, HW_GPIO_HIGH);
    HMI_Update_Speed(2, 13, 55);
    HW_GPIO_Write(GPIOB, GPIO_PIN_3, HW_GPIO_LOW);
}

// ==========================================
// 任务5：1000ms — LED指示灯等慢任务
// ==========================================
void task5_led(void)
{
    HW_GPIO_Toggle(GPIOC, GPIO_PIN_13);
    task_delay[5] = 1000;  // 1000ms
}
/* USER CODE END 4 */

/**
  * @brief  This function is executed in case of error occurrence.
  * @retval None
  */
void Error_Handler(void)
{
  /* USER CODE BEGIN Error_Handler_Debug */
  /* User can add his own implementation to report the HAL error return state */
  __disable_irq();
  while (1)
  {
  }
  /* USER CODE END Error_Handler_Debug */
}
#ifdef USE_FULL_ASSERT
/**
  * @brief  Reports the name of the source file and the source line number
  *         where the assert_param error has occurred.
  * @param  file: pointer to the source file name
  * @param  line: assert_param error line source number
  * @retval None
  */
void assert_failed(uint8_t *file, uint32_t line)
{
  /* USER CODE BEGIN 6 */
  /* User can add his own implementation to report the file name and line number,
     ex: printf("Wrong parameters value: file %s on line %d\r\n", file, line) */
  /* USER CODE END 6 */
}
#endif /* USE_FULL_ASSERT */
