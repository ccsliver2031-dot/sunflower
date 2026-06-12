/* USER CODE BEGIN Header */
/**
  * @file           : main.c
  * @brief          : 步进电机移植版 (基于V12) - 频率调速 + PB9方向
  */
/* USER CODE END Header */
/* Includes ------------------------------------------------------------------*/
#include "main.h"

/* Private includes ----------------------------------------------------------*/
/* USER CODE BEGIN Includes */
#include <string.h>
#include <stdio.h>
#include <stdlib.h>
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

UART_HandleTypeDef huart1;
UART_HandleTypeDef huart2;

/* USER CODE BEGIN PV */
#define RX_BUF_SIZE 256
uint8_t RxBuffer[RX_BUF_SIZE];  
volatile uint16_t RxCnt = 0;    
uint8_t rx_temp_byte;            

// === 1. 硬件引脚 (步进电机专用) ===
// 方向引脚 (PB9)
#define DIR_PORT        GPIOB
#define DIR_PIN         GPIO_PIN_9
// 红绿灯
#define LED_RED_PORT    GPIOE
#define LED_RED_PIN     GPIO_PIN_7
#define LED_GREEN_PORT  GPIOE
#define LED_GREEN_PIN   GPIO_PIN_8

// === 2. 核心状态 ===
volatile uint8_t Run_State = 0;     // 0=Stop, 1=FWD, 2=REV
volatile uint8_t flag_throttle = 0; // 0=松, 1=踩

// === 3. 标志位 ===
volatile uint32_t Last_Cmd_Time = 0;
volatile uint32_t CoolDown_Limit = 300;
volatile uint8_t flag_read_config = 0;

// === 4. 参数 (单位已改为 Hz) ===
// 步进电机最大频率通常在 1000-5000Hz 之间
const int32_t SYSTEM_MAX_FREQ = 2000; 
int32_t Config_Max_Speed   = 2000;    // 默认最大 2kHz
int32_t Config_Accel       = 20;      // 加速度 (Hz/10ms)，20代表1秒加速2000Hz
int32_t Config_Start_Speed = 200;     // 起步频率 (太低会抖动)

// === 5. 运行时 ===
int32_t Real_Target = 0;      
int32_t Current_Output = 0;   // 这里代表当前频率 (Hz)
uint8_t Last_Active_Dir = 1; 
/* USER CODE END PV */

/* Private function prototypes -----------------------------------------------*/
void SystemClock_Config(void);
static void MX_GPIO_Init(void);
static void MX_TIM1_Init(void);
static void MX_USART1_UART_Init(void);
static void MX_USART2_UART_Init(void);
/* USER CODE BEGIN PFP */

/* USER CODE END PFP */

/* Private user code ---------------------------------------------------------*/
/* USER CODE BEGIN 0 */

void Send_To_PC(char* str)
{
    HAL_UART_Transmit(&huart1, (uint8_t*)str, strlen(str), 100);
}

// === 核心驱动：设置步进电机频率 ===
// 输入: freq_hz (Hz)
void Motor_SetSpeed(int32_t freq_hz)
{
    if (freq_hz < 10) freq_hz = 10; 
    if (freq_hz > 20000) freq_hz = 20000; 

    // 1. 计算新的 ARR (周期)
    // 计数时钟为 1MHz (1000000), 公式: ARR = (1M / freq) - 1
    uint32_t new_arr = (1000000 / freq_hz) - 1;

    // 2. 计算新的 CCR (50% 占空比)
    uint32_t new_ccr = new_arr / 2;

    // 3. 修改寄存器 (TIM1 CH1)
    __HAL_TIM_SET_AUTORELOAD(&htim1, new_arr);
    __HAL_TIM_SET_COMPARE(&htim1, TIM_CHANNEL_1, new_ccr);
}

// 辅助 Hex 打印
#define DEBUG_HEX(dat, len) { \
    char h[10]; \
    for(int i=0; i<len; i++) { \
        sprintf(h, "%02X ", dat[i]); \
        Send_To_PC(h); \
    } \
    Send_To_PC("\r\n"); \
}

void HMI_Switch_Screen(uint16_t screen_id)
{
    uint8_t cmd_buf[10];
    cmd_buf[0]=0xEE; cmd_buf[1]=0xB1; cmd_buf[2]=0x00; 
    cmd_buf[3]=(screen_id>>8)&0xFF; cmd_buf[4]=screen_id&0xFF;
    cmd_buf[5]=0xFF; cmd_buf[6]=0xFC; cmd_buf[7]=0xFF; cmd_buf[8]=0xFF;
    HAL_UART_Transmit(&huart2, cmd_buf, 9, 50);
}

// 回传速度 (支持负数)
void HMI_Update_Speed(int32_t val)
{
    char str_val[16];
    sprintf(str_val, "%d", val); 
    
    int len = strlen(str_val);
    
    uint8_t cmd[32]; 
    int idx = 0;

    cmd[idx++] = 0xEE; cmd[idx++] = 0xB1; cmd[idx++] = 0x10; // 写指令
    cmd[idx++] = 0x00; cmd[idx++] = 0x00; // Screen 0
    cmd[idx++] = 0x00; cmd[idx++] = 0x05; // Control 5
    cmd[idx++] = 0x11; // 文本类型

    for(int i=0; i<len; i++) {
        cmd[idx++] = str_val[i];
    }

    cmd[idx++] = 0xFF; cmd[idx++] = 0xFC; cmd[idx++] = 0xFF; cmd[idx++] = 0xFF;

    HAL_UART_Transmit(&huart2, cmd, idx, 50);
}

// 读取函数
int HMI_Read_Value(uint16_t screen_id, uint16_t control_id)
{
    uint8_t cmd_buf[12];
    memset(RxBuffer, 0, RX_BUF_SIZE);
    RxCnt = 0; 
    
    cmd_buf[0]=0xEE; cmd_buf[1]=0xB1; cmd_buf[2]=0x11;
    cmd_buf[3]=(screen_id>>8)&0xFF; cmd_buf[4]=screen_id&0xFF;
    cmd_buf[5]=(control_id>>8)&0xFF; cmd_buf[6]=control_id&0xFF;
    cmd_buf[7]=0xFF; cmd_buf[8]=0xFC; cmd_buf[9]=0xFF; cmd_buf[10]=0xFF;
    
    HAL_UART_Transmit(&huart2, cmd_buf, 11, 50);
    HAL_Delay(100); 

    if(RxCnt == 0) return -1;
    
    Send_To_PC("[Debug] Read Hex: ");
    DEBUG_HEX(RxBuffer, RxCnt);

    for(int i=0; i < RxCnt - 8; i++) 
    {
        if(RxBuffer[i] == 0xEE && RxBuffer[i+1] == 0xB1) 
        {
             if(RxBuffer[i+6] == (control_id & 0xFF)) 
             {
                  return atoi((char*)&RxBuffer[i+8]); 
             }
        }
    }
    return -1; 
}

// === 感知层：串口中断 ===
void HAL_UART_RxCpltCallback(UART_HandleTypeDef *huart)
{
    if(huart->Instance == USART2)
    {
        uint32_t now = HAL_GetTick();
        
        if(RxCnt < RX_BUF_SIZE - 1) RxBuffer[RxCnt++] = rx_temp_byte;

        // 1. 读参
        if(rx_temp_byte == 0xC1) {
            flag_read_config = 1;
        }
        
        // 2. 油门 (D1/D0)
        else if(rx_temp_byte == 0xD1) { // 按下
            flag_throttle = 1; 
        }
        else if(rx_temp_byte == 0xD0) { // 松开
            flag_throttle = 0; 
        }
        
        // 3. 换挡 (A1/A2)
        else if(now - Last_Cmd_Time > CoolDown_Limit)
        {
            if(rx_temp_byte == 0xA1) // FWD
            {
                flag_throttle = 0; // 强制松油
                if(Run_State == 0) {
                    Run_State = 1; Last_Cmd_Time = now; CoolDown_Limit = 500;
                }
                else if(Run_State == 1) {
                    Run_State = 0; Last_Cmd_Time = now; CoolDown_Limit = 500;
                }
                else {
                    Last_Cmd_Time = now; 
                }
            }
            else if(rx_temp_byte == 0xA2) // REV
            {
                flag_throttle = 0; // 强制松油
                if(Run_State == 0) {
                    Run_State = 2; Last_Cmd_Time = now; CoolDown_Limit = 500;
                }
                else if(Run_State == 2) {
                    Run_State = 0; Last_Cmd_Time = now; CoolDown_Limit = 500;
                }
                else {
                    Last_Cmd_Time = now;
                }
            }
        }
        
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
  MX_TIM1_Init();
  MX_USART1_UART_Init();
  MX_USART2_UART_Init();
  /* USER CODE BEGIN 2 */
  HAL_UART_Receive_IT(&huart2, &rx_temp_byte, 1);
  
  // 硬件默认状态
  HAL_GPIO_WritePin(DIR_PORT, DIR_PIN, GPIO_PIN_SET); // 默认正向
  HAL_TIM_PWM_Start(&htim1, TIM_CHANNEL_1);    
// ★★★ 新增：强制开启高级定时器的主输出 ★★★
  // 如果没有这句，PA8 可能一直没有波形输出
  __HAL_TIM_MOE_ENABLE(&htim1);	
  
  Send_To_PC("\r\n=== Stepper System V1.0 Ready ===\r\n");
  
  int32_t final_freq = 0; // 最终频率
  char log_buf[64];
  int temp_val;
  uint32_t debug_timer = 0;
  uint32_t speed_refresh_timer = 0; 
  
  flag_throttle = 0; 
  /* USER CODE END 2 */

  /* Infinite loop */
  /* USER CODE BEGIN WHILE */
  while (1)
  {
    /* USER CODE END WHILE */

    /* USER CODE BEGIN 3 */
    
    // ==========================================
    // 1. 读参数
    // ==========================================
    if(flag_read_config == 1)
    {
        flag_read_config = 0; 
        
        if(Run_State == 0 && Current_Output == 0) 
        {
            Send_To_PC("Reading Params... \r\n");
            
            temp_val = HMI_Read_Value(1, 4); 
            if(temp_val != -1) Config_Max_Speed = temp_val; 
            HAL_Delay(20);
            
            temp_val = HMI_Read_Value(1, 5);
            if(temp_val != -1) Config_Start_Speed = temp_val;
            HAL_Delay(20);

            temp_val = HMI_Read_Value(1, 6);
            if(temp_val != -1) Config_Accel = temp_val;

            // 限制参数范围 (适配步进电机频率)
            if(Config_Max_Speed > 20000) Config_Max_Speed = 100000; // 限制 5kHz
            if(Config_Accel < 1) Config_Accel = 1;
            if(Config_Accel > 100) Config_Accel = 100;
            if(Config_Start_Speed > Config_Max_Speed) Config_Start_Speed = 0;

            sprintf(log_buf, "Done. MaxHz:%d, StartHz:%d, Acc:%d\r\n", 
                    Config_Max_Speed, Config_Start_Speed, Config_Accel);
            Send_To_PC(log_buf);
            HMI_Switch_Screen(0);
        }
        else
        {
            Send_To_PC("Err: Moving! Return Main.\r\n");
            HMI_Switch_Screen(0); 
        }
    }

    // ==========================================
    // 2. 目标设定
    // ==========================================
    if (Run_State != 0 && flag_throttle == 1) 
    {
        Real_Target = Config_Max_Speed;
        Last_Active_Dir = Run_State; 
        
        // 步进电机起步跳跃 (防止低频共振)
        if(Current_Output == 0 && Config_Start_Speed > 0) 
            Current_Output = Config_Start_Speed;
    }
    else 
    {
        Real_Target = 0; 
    }

    // ==========================================
    // 3. 平滑层 (Ramp)
    // ==========================================
    if (Current_Output < Real_Target) {
        Current_Output += Config_Accel; 
        if (Current_Output > Real_Target) Current_Output = Real_Target;
    }
    else if (Current_Output > Real_Target) {
        Current_Output -= Config_Accel;
        if (Current_Output < Real_Target) Current_Output = Real_Target;
    }

    // ==========================================
    // 4. 驱动层 (Stepper Driver)
    // ==========================================
    uint8_t effective_dir = 0;
    
    // 只有速度大于起步速度才认为有效，否则视为停止
    if(Current_Output >= Config_Start_Speed) effective_dir = Last_Active_Dir;
    else effective_dir = 0; 

    // === 方向控制 ===
    if(effective_dir == 1) // FWD
    {
        HAL_GPIO_WritePin(DIR_PORT, DIR_PIN, GPIO_PIN_SET); 
        final_freq = Current_Output; 
    }
    else if(effective_dir == 2) // REV
    {
        HAL_GPIO_WritePin(DIR_PORT, DIR_PIN, GPIO_PIN_RESET); 
        final_freq = Current_Output; 
    }
    else // Stop
    {
        final_freq = 0;
    }

    // === 频率输出 ===
    if(final_freq < Config_Start_Speed) {
        // 如果频率低于起步频率，直接停发脉冲 (CCR=0)
        __HAL_TIM_SET_COMPARE(&htim1, TIM_CHANNEL_1, 0);
    }
    else {
        // 正常发波
        Motor_SetSpeed(final_freq);
    }

    // ==========================================
    // 5. 红绿灯
    // ==========================================
    if(Run_State == 0) {
        HAL_GPIO_WritePin(LED_RED_PORT, LED_RED_PIN, GPIO_PIN_RESET); // 红亮
        HAL_GPIO_WritePin(LED_GREEN_PORT, LED_GREEN_PIN, GPIO_PIN_SET); // 绿灭
    } else {
        HAL_GPIO_WritePin(LED_RED_PORT, LED_RED_PIN, GPIO_PIN_SET); // 红灭
        HAL_GPIO_WritePin(LED_GREEN_PORT, LED_GREEN_PIN, GPIO_PIN_RESET); // 绿亮
    }

    // ==========================================
    // 6. 屏幕回传 (支持负数显示)
    // ==========================================
    if(HAL_GetTick() - speed_refresh_timer > 200)
    {
        if(flag_read_config == 0)
        {
            int32_t display_speed = Current_Output;
            
            // 如果是后退挡(REV)，显示负数
            if(Run_State == 2) 
            {
                display_speed = -Current_Output;
            }
            
            HMI_Update_Speed(display_speed);
        }
        speed_refresh_timer = HAL_GetTick();
    }

    // ==========================================
    // 7. 心跳
    // ==========================================
    if(HAL_GetTick() - debug_timer > 1000)
    {
        sprintf(log_buf, "[HB] Gear:%d | Gas:%d | Freq:%d Hz\r\n", 
                Run_State, flag_throttle, final_freq);
        Send_To_PC(log_buf);
        debug_timer = HAL_GetTick();
    }

    HAL_Delay(10); 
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

  /** Configure LSE Drive Capability
  */
  HAL_PWR_EnableBkUpAccess();
  __HAL_RCC_LSEDRIVE_CONFIG(RCC_LSEDRIVE_LOW);

  /** Initializes the RCC Oscillators according to the specified parameters
  * in the RCC_OscInitTypeDef structure.
  */
  RCC_OscInitStruct.OscillatorType = RCC_OSCILLATORTYPE_LSE|RCC_OSCILLATORTYPE_MSI;
  RCC_OscInitStruct.LSEState = RCC_LSE_ON;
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

  /** Enable MSI Auto calibration
  */
  HAL_RCCEx_EnableMSIPLLMode();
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

  TIM_MasterConfigTypeDef sMasterConfig = {0};
  TIM_OC_InitTypeDef sConfigOC = {0};
  TIM_IC_InitTypeDef sConfigIC = {0};
  TIM_BreakDeadTimeConfigTypeDef sBreakDeadTimeConfig = {0};

  /* USER CODE BEGIN TIM1_Init 1 */

  /* USER CODE END TIM1_Init 1 */
  htim1.Instance = TIM1;
  htim1.Init.Prescaler = 79;
  htim1.Init.CounterMode = TIM_COUNTERMODE_UP;
  htim1.Init.Period = 332;
  htim1.Init.ClockDivision = TIM_CLOCKDIVISION_DIV1;
  htim1.Init.RepetitionCounter = 0;
  htim1.Init.AutoReloadPreload = TIM_AUTORELOAD_PRELOAD_ENABLE;
  if (HAL_TIM_PWM_Init(&htim1) != HAL_OK)
  {
    Error_Handler();
  }
  if (HAL_TIM_IC_Init(&htim1) != HAL_OK)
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
  sConfigOC.Pulse = 500;
  sConfigOC.OCPolarity = TIM_OCPOLARITY_HIGH;
  sConfigOC.OCNPolarity = TIM_OCNPOLARITY_HIGH;
  sConfigOC.OCFastMode = TIM_OCFAST_DISABLE;
  sConfigOC.OCIdleState = TIM_OCIDLESTATE_RESET;
  sConfigOC.OCNIdleState = TIM_OCNIDLESTATE_RESET;
  if (HAL_TIM_PWM_ConfigChannel(&htim1, &sConfigOC, TIM_CHANNEL_1) != HAL_OK)
  {
    Error_Handler();
  }
  sConfigIC.ICPolarity = TIM_INPUTCHANNELPOLARITY_RISING;
  sConfigIC.ICSelection = TIM_ICSELECTION_DIRECTTI;
  sConfigIC.ICPrescaler = TIM_ICPSC_DIV1;
  sConfigIC.ICFilter = 0;
  if (HAL_TIM_IC_ConfigChannel(&htim1, &sConfigIC, TIM_CHANNEL_3) != HAL_OK)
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
  __HAL_RCC_GPIOA_CLK_ENABLE();
  __HAL_RCC_GPIOE_CLK_ENABLE();
  __HAL_RCC_GPIOB_CLK_ENABLE();

  /*Configure GPIO pin Output Level */
  HAL_GPIO_WritePin(GPIOE, GPIO_PIN_7|GPIO_PIN_8|GPIO_PIN_9, GPIO_PIN_SET);

  /*Configure GPIO pin Output Level */
  HAL_GPIO_WritePin(DIR_GPIO_Port, DIR_Pin, GPIO_PIN_RESET);

  /*Configure GPIO pins : PE7 PE8 PE9 */
  GPIO_InitStruct.Pin = GPIO_PIN_7|GPIO_PIN_8|GPIO_PIN_9;
  GPIO_InitStruct.Mode = GPIO_MODE_OUTPUT_PP;
  GPIO_InitStruct.Pull = GPIO_PULLUP;
  GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_LOW;
  HAL_GPIO_Init(GPIOE, &GPIO_InitStruct);

  /*Configure GPIO pin : DIR_Pin */
  GPIO_InitStruct.Pin = DIR_Pin;
  GPIO_InitStruct.Mode = GPIO_MODE_OUTPUT_PP;
  GPIO_InitStruct.Pull = GPIO_NOPULL;
  GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_LOW;
  HAL_GPIO_Init(DIR_GPIO_Port, &GPIO_InitStruct);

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
