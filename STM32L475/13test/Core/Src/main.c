/* USER CODE BEGIN Header */
/**
  * @file           
  */
/* USER CODE END Header */
/* Includes ------------------------------------------------------------------*/
#include "main.h"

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
TIM_HandleTypeDef htim1;
TIM_HandleTypeDef htim2;

UART_HandleTypeDef huart1;
UART_HandleTypeDef huart2;

/* USER CODE BEGIN PV */
// === 1. HMI 通信变量 ===
#define RX_BUF_SIZE 256
uint8_t RxBuffer[RX_BUF_SIZE];  
volatile uint16_t RxCnt = 0;    
uint8_t rx_temp_byte;           

// 标志位
volatile uint8_t flag_read_config = 0; // 收到 0x55 (去读参数)
volatile uint8_t flag_throttle    = 0; // 油门状态: 1=踩下(0x13), 0=松开(0x12)

// === 2. 电机控制变量 ===
const int32_t SYSTEM_MAX_PWM = 7999; 

// 配置参数 (从屏幕读取)
int32_t Config_Max_Speed = 0;   // 设定的最大速度 (ID 4)
int32_t Config_Start_Speed = 0; // 起步速度 (ID 5)
int32_t Config_Accel = 50;      // 加速度 (ID 6)

// 运行时变量
int32_t Real_Target = 0;    // 当前时刻的真正目标 (油门松开时为0，踩下时为Config_Max_Speed)
int32_t Current_Output = 0; // 当前实际输出 PWM
/* USER CODE END PV */

/* Private function prototypes -----------------------------------------------*/
void SystemClock_Config(void);
static void MX_GPIO_Init(void);
static void MX_TIM2_Init(void);
static void MX_USART1_UART_Init(void);
static void MX_TIM1_Init(void);
static void MX_USART2_UART_Init(void);
/* USER CODE BEGIN PFP */

/* USER CODE END PFP */

/* Private user code ---------------------------------------------------------*/
/* USER CODE BEGIN 0 */

// === 发送切换屏幕指令 ===
void HMI_Switch_Screen(uint16_t screen_id)
{
    uint8_t cmd_buf[10];
    
    // 指令格式: EE B1 00 [Scr_H] [Scr_L] FF FC FF FF
    // 00 是切换画面的指令码
    cmd_buf[0] = 0xEE; 
    cmd_buf[1] = 0xB1; 
    cmd_buf[2] = 0x00; // 0x00 = 切换画面指令
    cmd_buf[3] = (screen_id >> 8) & 0xFF; 
    cmd_buf[4] = screen_id & 0xFF;
    cmd_buf[5] = 0xFF; 
    cmd_buf[6] = 0xFC; 
    cmd_buf[7] = 0xFF; 
    cmd_buf[8] = 0xFF;
    
    HAL_UART_Transmit(&huart2, cmd_buf, 9, 50);
}


void Send_To_PC(char* str)
{
    HAL_UART_Transmit(&huart1, (uint8_t*)str, strlen(str), 100);
}

// 读取屏幕数值函数 (保持之前的逻辑)
// 打印 Hex 的辅助宏
#define DEBUG_HEX(dat, len) { \
    char h[10]; \
    for(int i=0; i<len; i++) { \
        sprintf(h, "%02X ", dat[i]); \
        Send_To_PC(h); \
    } \
    Send_To_PC("\r\n"); \
}

int HMI_Read_Value(uint16_t screen_id, uint16_t control_id)
{
    uint8_t cmd_buf[12];
    
    // 1. 清空缓冲区
    memset(RxBuffer, 0, RX_BUF_SIZE);
    RxCnt = 0; 

    // 2. 发送查询指令
    cmd_buf[0] = 0xEE; cmd_buf[1] = 0xB1; cmd_buf[2] = 0x11;
    cmd_buf[3] = (screen_id >> 8) & 0xFF; 
    cmd_buf[4] = screen_id & 0xFF;
    cmd_buf[5] = (control_id >> 8) & 0xFF;
    cmd_buf[6] = control_id & 0xFF;
    cmd_buf[7] = 0xFF; cmd_buf[8] = 0xFC; cmd_buf[9] = 0xFF; cmd_buf[10] = 0xFF;
    
    HAL_UART_Transmit(&huart2, cmd_buf, 11, 50);

    // 3. 等待回复 (增加延时到 100ms 确保足够)
    HAL_Delay(100); 

    // 4. 诊断逻辑
    if(RxCnt == 0)
    {
        // 根本没收到数据 -> 屏幕没理你 (通常是因为屏幕切走了，或者线没接好)
        Send_To_PC("[Error] Timeout: RxCnt is 0.\r\n");
        return -1;
    }
    else
    {
        // 收到数据了，看看是什么
        Send_To_PC("[Debug] Recv: ");
        DEBUG_HEX(RxBuffer, RxCnt);

        // 尝试解析
        for(int i=0; i < RxCnt - 8; i++) 
        {
            // 找头 EE B1
            if(RxBuffer[i] == 0xEE && RxBuffer[i+1] == 0xB1)
            {
                 // 检查 ID 是否匹配 (偏移量 +6)
                 if(RxBuffer[i+6] == (control_id & 0xFF)) 
                 {
                     return atoi((char*)&RxBuffer[i+8]); 
                 }
                 else
                 {
                     // 找到了头，但ID不对 (可能读串了)
                     char tmp[64];
                     sprintf(tmp, "[Error] ID Mismatch. Want: %02X, Got: %02X\r\n", 
                             (control_id & 0xFF), RxBuffer[i+6]);
                     Send_To_PC(tmp);
                 }
            }
        }
    }
    
    Send_To_PC("[Error] Parse Fail (Header not found).\r\n");
    return -1; 
}

// === 关键：中断回调处理所有指令 ===
void HAL_UART_RxCpltCallback(UART_HandleTypeDef *huart)
{
    if(huart->Instance == USART2)
    {
        // 1. 存数据 (录音)
        if(RxCnt < RX_BUF_SIZE - 1) RxBuffer[RxCnt++] = rx_temp_byte;
        
        // 2. 实时指令判断
        if(rx_temp_byte == 0x55) 
        {
            flag_read_config = 1; // 触发读取参数
        }
        else if(rx_temp_byte == 0x13)
        {
            flag_throttle = 1; // 油门踩下 (Start)
        }
        else if(rx_temp_byte == 0x12)
        {
            flag_throttle = 0; // 油门松开 (Stop)
        }
        
        // 继续监听
        HAL_UART_Receive_IT(&huart2, &rx_temp_byte, 1);
    }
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
  MX_TIM2_Init();
  MX_USART1_UART_Init();
  MX_TIM1_Init();
  MX_USART2_UART_Init();
  /* USER CODE BEGIN 2 */
  HAL_UART_Receive_IT(&huart2, &rx_temp_byte, 1);
  
  // 硬件启动
  HAL_GPIO_WritePin(GPIOA, GPIO_PIN_0, GPIO_PIN_RESET); 
  HAL_TIM_PWM_Start(&htim2, TIM_CHANNEL_2);      
  HAL_TIM_PWM_Start(&htim1, TIM_CHANNEL_1);      
  
  Send_To_PC("\r\n=== Motor Throttle System READY ===\r\n");
  Send_To_PC("1. Screen 1 Btn -> Send 0x55 (Config)\r\n");
  Send_To_PC("2. Screen 0 Btn -> Press 0x13 (Run), Release 0x12 (Stop)\r\n");
  
  char log_buf[64];
  int temp_Target, temp_Start, temp_Accel;
  /* USER CODE END 2 */

  /* Infinite loop */
  /* USER CODE BEGIN WHILE */
  while (1)
  {
    /* USER CODE END WHILE */

    /* USER CODE BEGIN 3 */
    
    // ==========================================
    // 1. 处理配置更新 (收到 0x55)
    // ==========================================
    if(flag_read_config == 1)
    {
        flag_read_config = 0; 
        
        // 临时停止电机，防止读取时卡顿导致失控
        // Real_Target = 0; 
        
        Send_To_PC("Reading Config... ");
        
        // 读取参数 (注意：这里我们读的是Screen 1的控件)
        temp_Target = HMI_Read_Value(1, 4);
			HAL_Delay(20); // 稍微歇一下
        temp_Start  = HMI_Read_Value(1, 5);
			HAL_Delay(20);
        temp_Accel  = HMI_Read_Value(1, 6);
					
        if(temp_Target != -1 && temp_Accel != -1)
        {
            Config_Max_Speed = temp_Target;
            Config_Start_Speed = temp_Start;
            Config_Accel = temp_Accel;
            
            // 安全限幅
            if(Config_Max_Speed > SYSTEM_MAX_PWM) Config_Max_Speed = SYSTEM_MAX_PWM;
            if(Config_Accel < 1) Config_Accel = 1;
            if(Config_Accel > 500) Config_Accel = 500;
            
            sprintf(log_buf, "OK. Max:%d, Start:%d, Accel:%d\r\n", 
                    Config_Max_Speed, Config_Start_Speed, Config_Accel);
            Send_To_PC(log_buf);
					Send_To_PC("Switching to Screen 0...\r\n");
            HMI_Switch_Screen(0);
        }
        else
        {
            Send_To_PC("Read Fail.\r\n");
        }
    }

    // ==========================================
    // 2. 油门逻辑处理 (决定此刻的目标)
    // ==========================================
    if(flag_throttle == 1) // 油门踩下
    {
        // 目标就是刚才读取的配置最高速度
        Real_Target = Config_Max_Speed;
        
        // [起步优化]: 如果电机当前停着，且配置了起步速度，直接跳过死区
        if(Current_Output == 0 && Config_Start_Speed > 0 && Real_Target > 0)
        {
            Current_Output = Config_Start_Speed;
        }
    }
    else // 油门松开 (0x12)
    {
        // 目标归零
        Real_Target = 0;
    }

    // ==========================================
    // 3. 平滑算法 (Current 追逐 Real_Target)
    // ==========================================
    if (Current_Output < Real_Target) 
    {
        Current_Output += Config_Accel; // 加速
        if (Current_Output > Real_Target) Current_Output = Real_Target;
    }
    else if (Current_Output > Real_Target) 
    {
        Current_Output -= Config_Accel; // 减速 (刹车也用同样的平滑度)
        if (Current_Output < Real_Target) Current_Output = Real_Target;
    }

    // ==========================================
    // 4. 硬件输出
    // ==========================================
    __HAL_TIM_SET_COMPARE(&htim2, TIM_CHANNEL_2, Current_Output);
    __HAL_TIM_SET_COMPARE(&htim1, TIM_CHANNEL_1, Current_Output);

    // 10ms 控制周期
    HAL_Delay(10); 
    
    // 只有踩油门时绿灯才闪，松开时常亮或常灭
    if(flag_throttle) HAL_GPIO_TogglePin(GPIOE, GPIO_PIN_8);
    else HAL_GPIO_WritePin(GPIOE, GPIO_PIN_8, GPIO_PIN_RESET); // 待机亮灯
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

/**
  * @brief TIM1 Initialization Function
  * @param None
  * @retval None
  */
static void MX_TIM1_Init(void)
{

  /* USER CODE BEGIN TIM1_Init 0 */

  /* USER CODE END TIM1_Init 0 */

  TIM_ClockConfigTypeDef sClockSourceConfig = {0};
  TIM_MasterConfigTypeDef sMasterConfig = {0};
  TIM_OC_InitTypeDef sConfigOC = {0};
  TIM_BreakDeadTimeConfigTypeDef sBreakDeadTimeConfig = {0};

  /* USER CODE BEGIN TIM1_Init 1 */

  /* USER CODE END TIM1_Init 1 */
  htim1.Instance = TIM1;
  htim1.Init.Prescaler = 0;
  htim1.Init.CounterMode = TIM_COUNTERMODE_UP;
  htim1.Init.Period = 7999;
  htim1.Init.ClockDivision = TIM_CLOCKDIVISION_DIV1;
  htim1.Init.RepetitionCounter = 0;
  htim1.Init.AutoReloadPreload = TIM_AUTORELOAD_PRELOAD_DISABLE;
  if (HAL_TIM_Base_Init(&htim1) != HAL_OK)
  {
    Error_Handler();
  }
  sClockSourceConfig.ClockSource = TIM_CLOCKSOURCE_INTERNAL;
  if (HAL_TIM_ConfigClockSource(&htim1, &sClockSourceConfig) != HAL_OK)
  {
    Error_Handler();
  }
  if (HAL_TIM_PWM_Init(&htim1) != HAL_OK)
  {
    Error_Handler();
  }
  sMasterConfig.MasterOutputTrigger = TIM_TRGO_RESET;
  sMasterConfig.MasterOutputTrigger2 = TIM_TRGO2_RESET;
  sMasterConfig.MasterSlaveMode = TIM_MASTERSLAVEMODE_DISABLE;
  if (HAL_TIMEx_MasterConfigSynchronization(&htim1, &sMasterConfig) != HAL_OK)
  {
    Error_Handler();
  }
  sConfigOC.OCMode = TIM_OCMODE_PWM1;
  sConfigOC.Pulse = 0;
  sConfigOC.OCPolarity = TIM_OCPOLARITY_HIGH;
  sConfigOC.OCNPolarity = TIM_OCNPOLARITY_HIGH;
  sConfigOC.OCFastMode = TIM_OCFAST_DISABLE;
  sConfigOC.OCIdleState = TIM_OCIDLESTATE_RESET;
  sConfigOC.OCNIdleState = TIM_OCNIDLESTATE_RESET;
  if (HAL_TIM_PWM_ConfigChannel(&htim1, &sConfigOC, TIM_CHANNEL_1) != HAL_OK)
  {
    Error_Handler();
  }
  sBreakDeadTimeConfig.OffStateRunMode = TIM_OSSR_DISABLE;
  sBreakDeadTimeConfig.OffStateIDLEMode = TIM_OSSI_DISABLE;
  sBreakDeadTimeConfig.LockLevel = TIM_LOCKLEVEL_OFF;
  sBreakDeadTimeConfig.DeadTime = 0;
  sBreakDeadTimeConfig.BreakState = TIM_BREAK_DISABLE;
  sBreakDeadTimeConfig.BreakPolarity = TIM_BREAKPOLARITY_HIGH;
  sBreakDeadTimeConfig.BreakFilter = 0;
  sBreakDeadTimeConfig.Break2State = TIM_BREAK2_DISABLE;
  sBreakDeadTimeConfig.Break2Polarity = TIM_BREAK2POLARITY_HIGH;
  sBreakDeadTimeConfig.Break2Filter = 0;
  sBreakDeadTimeConfig.AutomaticOutput = TIM_AUTOMATICOUTPUT_DISABLE;
  if (HAL_TIMEx_ConfigBreakDeadTime(&htim1, &sBreakDeadTimeConfig) != HAL_OK)
  {
    Error_Handler();
  }
  /* USER CODE BEGIN TIM1_Init 2 */

  /* USER CODE END TIM1_Init 2 */
  HAL_TIM_MspPostInit(&htim1);

}

/**
  * @brief TIM2 Initialization Function
  * @param None
  * @retval None
  */
static void MX_TIM2_Init(void)
{

  /* USER CODE BEGIN TIM2_Init 0 */

  /* USER CODE END TIM2_Init 0 */

  TIM_ClockConfigTypeDef sClockSourceConfig = {0};
  TIM_MasterConfigTypeDef sMasterConfig = {0};
  TIM_OC_InitTypeDef sConfigOC = {0};

  /* USER CODE BEGIN TIM2_Init 1 */

  /* USER CODE END TIM2_Init 1 */
  htim2.Instance = TIM2;
  htim2.Init.Prescaler = 0;
  htim2.Init.CounterMode = TIM_COUNTERMODE_UP;
  htim2.Init.Period = 7999;
  htim2.Init.ClockDivision = TIM_CLOCKDIVISION_DIV1;
  htim2.Init.AutoReloadPreload = TIM_AUTORELOAD_PRELOAD_DISABLE;
  if (HAL_TIM_Base_Init(&htim2) != HAL_OK)
  {
    Error_Handler();
  }
  sClockSourceConfig.ClockSource = TIM_CLOCKSOURCE_INTERNAL;
  if (HAL_TIM_ConfigClockSource(&htim2, &sClockSourceConfig) != HAL_OK)
  {
    Error_Handler();
  }
  if (HAL_TIM_PWM_Init(&htim2) != HAL_OK)
  {
    Error_Handler();
  }
  sMasterConfig.MasterOutputTrigger = TIM_TRGO_RESET;
  sMasterConfig.MasterSlaveMode = TIM_MASTERSLAVEMODE_DISABLE;
  if (HAL_TIMEx_MasterConfigSynchronization(&htim2, &sMasterConfig) != HAL_OK)
  {
    Error_Handler();
  }
  sConfigOC.OCMode = TIM_OCMODE_PWM1;
  sConfigOC.Pulse = 0;
  sConfigOC.OCPolarity = TIM_OCPOLARITY_HIGH;
  sConfigOC.OCFastMode = TIM_OCFAST_DISABLE;
  if (HAL_TIM_PWM_ConfigChannel(&htim2, &sConfigOC, TIM_CHANNEL_2) != HAL_OK)
  {
    Error_Handler();
  }
  /* USER CODE BEGIN TIM2_Init 2 */

  /* USER CODE END TIM2_Init 2 */
  HAL_TIM_MspPostInit(&htim2);

}

/**
  * @brief USART1 Initialization Function
  * @param None
  * @retval None
  */
static void MX_USART1_UART_Init(void)
{

  /* USER CODE BEGIN USART1_Init 0 */

  /* USER CODE END USART1_Init 0 */

  /* USER CODE BEGIN USART1_Init 1 */

  /* USER CODE END USART1_Init 1 */
  huart1.Instance = USART1;
  huart1.Init.BaudRate = 115200;
  huart1.Init.WordLength = UART_WORDLENGTH_8B;
  huart1.Init.StopBits = UART_STOPBITS_1;
  huart1.Init.Parity = UART_PARITY_NONE;
  huart1.Init.Mode = UART_MODE_TX_RX;
  huart1.Init.HwFlowCtl = UART_HWCONTROL_NONE;
  huart1.Init.OverSampling = UART_OVERSAMPLING_16;
  huart1.Init.OneBitSampling = UART_ONE_BIT_SAMPLE_DISABLE;
  huart1.AdvancedInit.AdvFeatureInit = UART_ADVFEATURE_NO_INIT;
  if (HAL_UART_Init(&huart1) != HAL_OK)
  {
    Error_Handler();
  }
  /* USER CODE BEGIN USART1_Init 2 */

  /* USER CODE END USART1_Init 2 */

}

/**
  * @brief USART2 Initialization Function
  * @param None
  * @retval None
  */
static void MX_USART2_UART_Init(void)
{

  /* USER CODE BEGIN USART2_Init 0 */

  /* USER CODE END USART2_Init 0 */

  /* USER CODE BEGIN USART2_Init 1 */

  /* USER CODE END USART2_Init 1 */
  huart2.Instance = USART2;
  huart2.Init.BaudRate = 115200;
  huart2.Init.WordLength = UART_WORDLENGTH_8B;
  huart2.Init.StopBits = UART_STOPBITS_1;
  huart2.Init.Parity = UART_PARITY_NONE;
  huart2.Init.Mode = UART_MODE_TX_RX;
  huart2.Init.HwFlowCtl = UART_HWCONTROL_NONE;
  huart2.Init.OverSampling = UART_OVERSAMPLING_16;
  huart2.Init.OneBitSampling = UART_ONE_BIT_SAMPLE_DISABLE;
  huart2.AdvancedInit.AdvFeatureInit = UART_ADVFEATURE_NO_INIT;
  if (HAL_UART_Init(&huart2) != HAL_OK)
  {
    Error_Handler();
  }
  /* USER CODE BEGIN USART2_Init 2 */

  /* USER CODE END USART2_Init 2 */

}

/**
  * @brief GPIO Initialization Function
  * @param None
  * @retval None
  */
static void MX_GPIO_Init(void)
{
  GPIO_InitTypeDef GPIO_InitStruct = {0};
  /* USER CODE BEGIN MX_GPIO_Init_1 */

  /* USER CODE END MX_GPIO_Init_1 */

  /* GPIO Ports Clock Enable */
  __HAL_RCC_GPIOC_CLK_ENABLE();
  __HAL_RCC_GPIOH_CLK_ENABLE();
  __HAL_RCC_GPIOA_CLK_ENABLE();
  __HAL_RCC_GPIOE_CLK_ENABLE();
  __HAL_RCC_GPIOD_CLK_ENABLE();

  /*Configure GPIO pin Output Level */
  HAL_GPIO_WritePin(GPIOA, GPIO_PIN_0, GPIO_PIN_RESET);

  /*Configure GPIO pin : PC13 */
  GPIO_InitStruct.Pin = GPIO_PIN_13;
  GPIO_InitStruct.Mode = GPIO_MODE_INPUT;
  GPIO_InitStruct.Pull = GPIO_PULLDOWN;
  HAL_GPIO_Init(GPIOC, &GPIO_InitStruct);

  /*Configure GPIO pin : PA0 */
  GPIO_InitStruct.Pin = GPIO_PIN_0;
  GPIO_InitStruct.Mode = GPIO_MODE_OUTPUT_PP;
  GPIO_InitStruct.Pull = GPIO_NOPULL;
  GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_LOW;
  HAL_GPIO_Init(GPIOA, &GPIO_InitStruct);

  /*Configure GPIO pins : PD8 PD9 KEY_SWITCH_Pin */
  GPIO_InitStruct.Pin = GPIO_PIN_8|GPIO_PIN_9|KEY_SWITCH_Pin;
  GPIO_InitStruct.Mode = GPIO_MODE_INPUT;
  GPIO_InitStruct.Pull = GPIO_PULLUP;
  HAL_GPIO_Init(GPIOD, &GPIO_InitStruct);

  /* USER CODE BEGIN MX_GPIO_Init_2 */

  /* USER CODE END MX_GPIO_Init_2 */
}

/* USER CODE BEGIN 4 */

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
