/* USER CODE BEGIN Header */
/**
  ******************************************************************************
  * @file           : main.c
  * @brief          : Main program body
  ******************************************************************************
  * @attention
  *
  * Copyright (c) 2025 STMicroelectronics.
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
#include "tim.h"
#include "gpio.h"

/* Private includes ----------------------------------------------------------*/
/* USER CODE BEGIN Includes */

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
// 目标脉冲数
volatile uint32_t g_pulse_target = 0;
// 当前已发送计数
volatile uint32_t g_pulse_count = 0;
/* USER CODE END PV */

/* Private function prototypes -----------------------------------------------*/
void SystemClock_Config(void);
/* USER CODE BEGIN PFP */
void Send_Pulses(uint32_t count, uint32_t freq_hz);
/* USER CODE END PFP */

/* Private user code ---------------------------------------------------------*/
/* USER CODE BEGIN 0 */
/**
 * @brief  控制 PE8 (绿色LED) 发送指定个数和频率的方波
 * @param  freq: 频率 (Hz)，建议 1~10Hz 用于肉眼观察
 * @param  count: 脉冲个数 (闪烁次数)
 */
void Pulse_Fire_PE8(uint32_t freq, uint32_t count)
{
    if (count == 0 || freq == 0) return;

    // 1. 计算 ARR (自动重装载值)
    // 公式：ARR = (定时器时钟 / 目标频率) - 1
    // 我们在 CubeMX 设置 PSC=7999，所以定时器时钟是 10,000Hz
    uint32_t arr_value = (10000 / freq) - 1;

    // 2. 更新 ARR (控制速度)
    __HAL_TIM_SET_AUTORELOAD(&htim1, arr_value);

    // 3. 更新 CCR (控制占空比，保持 50% 方波)
    // 注意：互补通道 CH1N 也是用 TIM_CHANNEL_1 的比较值
    __HAL_TIM_SET_COMPARE(&htim1, TIM_CHANNEL_1, (arr_value + 1) / 2);

    // 4. 重置计数变量
    g_pulse_target = count;
    g_pulse_count = 0;

    // 5. 清除更新标志位
    // 防止一启动定时器就立刻触发一次中断，导致计数不准
    __HAL_TIM_CLEAR_FLAG(&htim1, TIM_FLAG_UPDATE);

    // 6. 启动“监工” (Update 中断)
    HAL_TIM_Base_Start_IT(&htim1);

    // 7. 启动“苦力” (PE8 输出)
    // 注意：PE8 是 TIM1_CH1N，必须使用 HAL_TIMEx_PWMN_Start
    HAL_TIMEx_PWMN_Start (&htim1, TIM_CHANNEL_1);
}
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
  MX_TIM1_Init();
  /* USER CODE BEGIN 2 */
  
  /* USER CODE BEGIN 2 */
// 初始化时先把 LED 灭掉
HAL_GPIO_WritePin(GPIOE, GPIO_PIN_8, GPIO_PIN_SET);
  /* USER CODE END 2 */

  /* Infinite loop */
  /* USER CODE BEGIN WHILE */
  while (1)
  {
    /* USER CODE END WHILE */

    /* USER CODE BEGIN 3 */
/* 在 while(1) 内部 */
while (1)
{
    // --- 场景 1：慢速 ---
    // 效果：绿色 LED 以 2Hz 速度闪烁 4 次 (哒...哒...哒...哒...)
    Pulse_Fire_PE8(2, 4);
    
    // 休息 3 秒，方便区分
    HAL_Delay(3000);

    // --- 场景 2：快速 ---
    // 效果：绿色 LED 以 10Hz 速度急促闪烁 15 次
    Pulse_Fire_PE8(10, 15);

    // 休息 3 秒
    HAL_Delay(3000);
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

  /** Configure the main internal regulator output voltage
  */
  if (HAL_PWREx_ControlVoltageScaling(PWR_REGULATOR_VOLTAGE_SCALE1) != HAL_OK)
  {
    Error_Handler();
  }

  /** Initializes the RCC Oscillators according to the specified parameters
  * in the RCC_OscInitTypeDef structure.
  */
  RCC_OscInitStruct.OscillatorType = RCC_OSCILLATORTYPE_MSI;
  RCC_OscInitStruct.MSIState = RCC_MSI_ON;
  RCC_OscInitStruct.MSICalibrationValue = 0;
  RCC_OscInitStruct.MSIClockRange = RCC_MSIRANGE_6;
  RCC_OscInitStruct.PLL.PLLState = RCC_PLL_ON;
  RCC_OscInitStruct.PLL.PLLSource = RCC_PLLSOURCE_MSI;
  RCC_OscInitStruct.PLL.PLLM = 1;
  RCC_OscInitStruct.PLL.PLLN = 40;
  RCC_OscInitStruct.PLL.PLLP = RCC_PLLP_DIV7;
  RCC_OscInitStruct.PLL.PLLQ = RCC_PLLQ_DIV2;
  RCC_OscInitStruct.PLL.PLLR = RCC_PLLR_DIV2;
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
  RCC_ClkInitStruct.APB1CLKDivider = RCC_HCLK_DIV1;
  RCC_ClkInitStruct.APB2CLKDivider = RCC_HCLK_DIV1;

  if (HAL_RCC_ClockConfig(&RCC_ClkInitStruct, FLASH_LATENCY_4) != HAL_OK)
  {
    Error_Handler();
  }
}

/* USER CODE BEGIN 4 */
void HAL_TIM_PeriodElapsedCallback(TIM_HandleTypeDef *htim)
{
    // 确保是 TIM1 触发的中断
    if (htim->Instance == TIM1)
    {
        // 监工记账：又发完了一个波
        g_pulse_count++;

        // 检查任务是否完成
        if (g_pulse_count >= g_pulse_target)
        {
            // 1. 停止 PWM 输出 (PE8)
            HAL_TIMEx_PWMN_Stop(&htim1, TIM_CHANNEL_1);

            // 2. 停止定时器中断 (监工下班)
            HAL_TIM_Base_Stop_IT(&htim1);

            // 3. (可选) 强制熄灭 LED
            // 防止 PWM 刚好停在高电平，导致 LED 常亮
            // 根据原理图，LED 接高电平是灭还是亮？
            // 通常开发板是低电平亮。这里置高(SET)以确保熄灭。
            HAL_GPIO_WritePin(GPIOE, GPIO_PIN_8, GPIO_PIN_SET);
        }
    }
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
