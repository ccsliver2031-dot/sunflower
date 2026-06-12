/* USER CODE BEGIN Header */
/**
  * @file           : main.c
  * @brief          : 步进电机控制器 V21 (Bug修复: 任意状态均可返回主页)
  * @platform       : STM32L475
  * @logic          : 
  * 1. 修复挂档状态下无法从设置页返回 Screen0 的问题
  * 2. 保持空挡停车时才允许“读取并更新参数”的安全逻辑
  */
/* USER CODE END Header */

/* Includes ------------------------------------------------------------------*/
#include "main.h"
#include <string.h>
#include <stdio.h>
#include <stdlib.h>

/* Private variables ---------------------------------------------------------*/
TIM_HandleTypeDef htim1;
UART_HandleTypeDef huart1;
UART_HandleTypeDef huart2;

/* USER CODE BEGIN PV */
// ==========================================
// 1. 调度器与硬件定义
// ==========================================
#define PERIOD_MOTOR   1      // 1000Hz 
#define PERIOD_HMI     20     // 50Hz 
#define PERIOD_HEART   500    // 1Hz 

#define DIR_PORT        GPIOB
#define DIR_PIN         GPIO_PIN_9
#define LED_GEAR_PORT   GPIOE
#define LED_RED_PIN     GPIO_PIN_7
#define LED_GREEN_PIN   GPIO_PIN_8
#define LED_HEART_PORT  GPIOC
#define LED_HEART_PIN   GPIO_PIN_6

uint32_t time_last_motor = 0;
uint32_t time_last_hmi = 0;
uint32_t time_last_heart = 0;

// ==========================================
// 2. 全局业务变量
// ==========================================
#define MODE_IDLE       0
#define MODE_THROTTLE   1 
#define MODE_PULSE      2 

volatile uint8_t System_Mode = MODE_IDLE;

#define RX_BUF_SIZE 256
uint8_t RxBuffer[RX_BUF_SIZE];  
volatile uint16_t RxCnt = 0;    
uint8_t rx_temp_byte;            

volatile uint8_t flag_throttle = 0; 
// ★★★ 修改点：拆分两个标志位 ★★★
volatile uint8_t flag_read_req = 0;    // 请求读取并返回 (安全时)
volatile uint8_t flag_just_return = 0; // 请求直接返回 (不安全时)

volatile uint8_t Run_State = 0;     
volatile uint32_t Last_Cmd_Time = 0;
volatile uint32_t CoolDown_Limit = 300;

int32_t Config_Max_Speed   = 18000;    
int32_t Config_Start_Speed = 150;     
int32_t Config_Accel       = 20;      
uint32_t User_Set_Pulses   = 16000;  

int32_t Current_Output = 0;   
int32_t Real_Target = 0;      
uint8_t Last_Active_Dir = 1;

volatile uint32_t Current_Pulses = 0; 
uint32_t Real_Accel_Dist = 0;
uint32_t Decel_Trigger_Point = 0;
uint8_t  Pulse_Run_State = 0; 

// ==========================================
// 3. HMI 状态机
// ==========================================
typedef enum {
    HMI_IDLE,
    HMI_READ_STEP1_TX, HMI_READ_STEP1_RX,
    HMI_READ_STEP2_TX, HMI_READ_STEP2_RX,
    HMI_READ_STEP3_TX, HMI_READ_STEP3_RX,
    HMI_READ_STEP4_TX, HMI_READ_STEP4_RX,
    HMI_READ_DONE
} HMI_State_t;

HMI_State_t hmi_fsm_state = HMI_IDLE;
uint32_t hmi_wait_timer = 0;

/* USER CODE END PV */

/* Private function prototypes -----------------------------------------------*/
void SystemClock_Config(void);
static void MX_GPIO_Init(void);
static void MX_TIM1_Init(void);
static void MX_USART1_UART_Init(void);
static void MX_USART2_UART_Init(void);

void Send_To_PC(char* str);
void Motor_SetSpeed(int32_t freq_hz);
void Task_Motor_Physics(void);
void Task_HMI_Manager(void);
void Task_Heartbeat_LED(void);
void HMI_Send_Query(uint16_t screen_id, uint16_t control_id);
int HMI_Parse_Rx(uint16_t control_id);
void HMI_Update_Pulse_Text5(uint32_t val);
void HMI_Update_Speed_Text6(int32_t val);
void HMI_Switch_Screen(uint16_t screen_id);

/* USER CODE BEGIN 0 */

// === 1. 串口接收中断 (V21 修复逻辑) ===
void HAL_UART_RxCpltCallback(UART_HandleTypeDef *huart)
{
    if(huart->Instance == USART2)
    {
        uint32_t now = HAL_GetTick();
        if(RxCnt < RX_BUF_SIZE - 1) RxBuffer[RxCnt++] = rx_temp_byte;

        // --- C1: 返回键逻辑拆分 ---
        if(rx_temp_byte == 0xC1) 
        {
            // 情况 A: 安全状态 (停车+空挡) -> 允许读取参数 -> 然后返回
            if(Run_State == 0 && System_Mode == MODE_IDLE && Current_Output == 0) {
                flag_read_req = 1; 
            } 
            // 情况 B: 不安全状态 (挂档或运动) -> 禁止读取 -> 但强制返回 Screen0
            else {
                flag_just_return = 1; 
            }
        }
        
        // D2: 脉冲模式启动
        else if(rx_temp_byte == 0xD2) 
        {
            if(Run_State != 0 && System_Mode == MODE_IDLE)
            {
                System_Mode = MODE_PULSE;
                Current_Pulses = 0; Pulse_Run_State = 0; flag_throttle = 0;        
                Last_Active_Dir = Run_State; 
                Send_To_PC("[D2] Pulse Start\r\n");
            }
        }
        
        // D1/D0: 油门
        else if(rx_temp_byte == 0xD1) { 
            if(Run_State != 0 && System_Mode != MODE_PULSE) {
                flag_throttle = 1; System_Mode = MODE_THROTTLE;
            }
        }
        else if(rx_temp_byte == 0xD0) { flag_throttle = 0; }

        // A1/A2: 换挡 (V17 速度锁死逻辑)
        if(Current_Output == 0 && System_Mode != MODE_PULSE && (now - Last_Cmd_Time > CoolDown_Limit))
        {
            if(rx_temp_byte == 0xA1) { 
                flag_throttle = 0; System_Mode = MODE_IDLE; 
                if(Run_State == 0) Run_State = 1; else if(Run_State == 1) Run_State = 0; 
                Last_Cmd_Time = now; CoolDown_Limit=500; 
                Send_To_PC("[Gear] FWD Shift\r\n");
            }
            else if(rx_temp_byte == 0xA2) { 
                flag_throttle = 0; System_Mode = MODE_IDLE; 
                if(Run_State == 0) Run_State = 2; else if(Run_State == 2) Run_State = 0; 
                Last_Cmd_Time = now; CoolDown_Limit=500; 
                Send_To_PC("[Gear] REV Shift\r\n");
            }
        }
        else if ((rx_temp_byte == 0xA1 || rx_temp_byte == 0xA2) && Current_Output > 0) {
            Send_To_PC("[Gear] Blocked! Speed > 0\r\n");
        }
        
        HAL_UART_Receive_IT(&huart2, &rx_temp_byte, 1);
    }
}

// === 2. 定时器中断 ===
void HAL_TIM_PeriodElapsedCallback(TIM_HandleTypeDef *htim)
{
    if(htim->Instance == TIM1 && System_Mode == MODE_PULSE)
    {
        Current_Pulses++;
        if(Current_Pulses >= User_Set_Pulses)
        {
            __HAL_TIM_SET_COMPARE(&htim1, TIM_CHANNEL_1, 0); 
            System_Mode = MODE_IDLE; Current_Output = 0;
        }
    }
}
/* USER CODE END 0 */

int main(void)
{
  HAL_Init();
  SystemClock_Config();
  MX_GPIO_Init();
  MX_TIM1_Init();
  MX_USART1_UART_Init();
  MX_USART2_UART_Init();

  /* USER CODE BEGIN 2 */
  HAL_UART_Receive_IT(&huart2, &rx_temp_byte, 1);
  HAL_TIM_Base_Start_IT(&htim1); 
  HAL_TIM_PWM_Start(&htim1, TIM_CHANNEL_1);
  __HAL_TIM_MOE_ENABLE(&htim1);
  __HAL_TIM_SET_COMPARE(&htim1, TIM_CHANNEL_1, 0); 

  Send_To_PC("=== System V21 (Return Fix) Ready ===\r\n");

  uint32_t now = HAL_GetTick();
  time_last_motor = now; time_last_hmi = now; time_last_heart = now;
  /* USER CODE END 2 */

  /* USER CODE BEGIN WHILE */
  while (1)
  {
    /* USER CODE END WHILE */

    /* USER CODE BEGIN 3 */
    now = HAL_GetTick();

    // 调度器
    if (now - time_last_motor >= PERIOD_MOTOR) {
        time_last_motor = now; Task_Motor_Physics();
    }
    if (now - time_last_hmi >= PERIOD_HMI) {
        time_last_hmi = now; Task_HMI_Manager();
    }
    if (now - time_last_heart >= PERIOD_HEART) {
        time_last_heart = now; Task_Heartbeat_LED();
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
  HAL_GPIO_WritePin(GPIOC, GPIO_PIN_6, GPIO_PIN_RESET);

  /*Configure GPIO pin Output Level */
  HAL_GPIO_WritePin(DIR_GPIO_Port, DIR_Pin, GPIO_PIN_RESET);

  /*Configure GPIO pins : PE7 PE8 PE9 */
  GPIO_InitStruct.Pin = GPIO_PIN_7|GPIO_PIN_8|GPIO_PIN_9;
  GPIO_InitStruct.Mode = GPIO_MODE_OUTPUT_PP;
  GPIO_InitStruct.Pull = GPIO_PULLUP;
  GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_LOW;
  HAL_GPIO_Init(GPIOE, &GPIO_InitStruct);

  /*Configure GPIO pin : PC6 */
  GPIO_InitStruct.Pin = GPIO_PIN_6;
  GPIO_InitStruct.Mode = GPIO_MODE_OUTPUT_PP;
  GPIO_InitStruct.Pull = GPIO_PULLUP;
  GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_HIGH;
  HAL_GPIO_Init(GPIOC, &GPIO_InitStruct);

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
// ===============================================
// ★★★ S-Curve 核心算法 V26 (全对称镜像版) ★★★
// ===============================================
// 原理：无论当前在哪，只看"离边缘有多近"。
// 离 0Hz 近 -> 变软 (Soft Bottom)
// 离 MaxHz 近 -> 变软 (Soft Top)
// 中间 -> 硬 (Linear)
int32_t Calculate_Dynamic_Accel(int32_t cur, int32_t target, int32_t max_acc)
{
    // 1. 计算"离两头的距离"
    int32_t dist_to_bottom = cur;              // 离 0 的距离
    int32_t dist_to_top    = Config_Max_Speed - cur; // 离 Max 的距离
    
    // 如果是在减速过程(target < cur)，逻辑是一样的，因为我们关注的是绝对速度位置
    
    // 2. 找出最近的边界 (你是离底近，还是离顶近？)
    int32_t closest_edge = (dist_to_bottom < dist_to_top) ? dist_to_bottom : dist_to_top;
    
    int32_t step = 0;
    
    // 3. 定义柔性区宽度 (比如总速度的 20%)
    // 18000Hz 时，3600Hz 以下和 14400Hz 以上都是柔性区
    int32_t soft_zone = Config_Max_Speed / 5; 
    
    // 4. 计算加速度
    if (closest_edge < soft_zone)
    {
        // 进入柔性区，按比例缩小加速度
        step = max_acc * closest_edge / soft_zone;
        
        // ★ 核心防爬行补丁 ★
        // 限制最小加速度，防止在最后 50Hz 时出现 Zeno悖论(永远减不到0)
        // 强制最小变化量为 5 (即 5000Hz/s)，保证最后几步干脆利落
        int32_t min_limit = 5; 
        if(step < min_limit) step = min_limit;
    }
    else
    {
        // 中间线性区，全速
        step = max_acc;
    }
    
    // 5. 最终兜底：不能超过物理差距 (防止震荡)
    int32_t delta = abs(target - cur);
    if(step > delta) step = delta;
    
    return step;
}

// ===============================================
// 任务 1: 电机物理运算 (S-Curve & No-Buffer)
// ===============================================
void Task_Motor_Physics(void)
{
    int32_t dynamic_step = 0;

    if(System_Mode == MODE_PULSE)
    {
        if(Pulse_Run_State == 0) {
            Pulse_Run_State = 1; Current_Output = Config_Start_Speed;
        }
        if(Pulse_Run_State == 1) // 加速
        {
            dynamic_step = Calculate_Dynamic_Accel(Current_Output, Config_Max_Speed, Config_Accel);
            if (Current_Output < Config_Max_Speed) Current_Output += dynamic_step;
            
            if (Current_Output >= Config_Max_Speed) {
                Current_Output = Config_Max_Speed;
                Real_Accel_Dist = Current_Pulses;
                Pulse_Run_State = 2; // 进匀速
                
                // 去除缓冲，直接对称计算
                if(User_Set_Pulses > Real_Accel_Dist) Decel_Trigger_Point = User_Set_Pulses - Real_Accel_Dist;
                else Decel_Trigger_Point = Current_Pulses;
            }
            else if (Current_Pulses >= User_Set_Pulses / 2) {
                Pulse_Run_State = 3; 
            }
        }
        else if(Pulse_Run_State == 2) // 匀速
        {
            Current_Output = Config_Max_Speed;
            if(Current_Pulses >= Decel_Trigger_Point) Pulse_Run_State = 3;
        }
        else if(Pulse_Run_State == 3) // 减速
        {
            dynamic_step = Calculate_Dynamic_Accel(Current_Output, Config_Start_Speed, Config_Accel);
            if (Current_Output > Config_Start_Speed) Current_Output -= dynamic_step;
            if (Current_Output < Config_Start_Speed) Current_Output = Config_Start_Speed;
        }
        Last_Active_Dir = Run_State;
    }
    else // 油门模式
    {
        if (Run_State != 0 && flag_throttle == 1 && System_Mode == MODE_THROTTLE) {
            Real_Target = Config_Max_Speed; Last_Active_Dir = Run_State; 
            if(Current_Output == 0 && Config_Start_Speed > 0) Current_Output = Config_Start_Speed;
        } else {
            Real_Target = 0; 
        }

        int32_t calc_target = (Real_Target == 0) ? Config_Start_Speed : Real_Target;
        dynamic_step = Calculate_Dynamic_Accel(Current_Output, calc_target, Config_Accel);

        if (Current_Output < Real_Target) {
            Current_Output += dynamic_step; if (Current_Output > Real_Target) Current_Output = Real_Target;
        }
        else if (Current_Output > Real_Target) {
            Current_Output -= dynamic_step; if (Current_Output < Real_Target) Current_Output = Real_Target;
        }
        
        if(Current_Output <= Config_Start_Speed && Real_Target == 0) {
            Current_Output = 0;
            if(flag_throttle == 0 && System_Mode == MODE_THROTTLE) System_Mode = MODE_IDLE; 
        }
    }

    uint8_t effective_dir = 0;
    if(Current_Output > 0 && Run_State != 0) effective_dir = Last_Active_Dir;
    
    if(effective_dir == 1) HAL_GPIO_WritePin(DIR_PORT, DIR_PIN, GPIO_PIN_SET);
    else if(effective_dir == 2) HAL_GPIO_WritePin(DIR_PORT, DIR_PIN, GPIO_PIN_RESET);
    
    if(effective_dir == 0 || Current_Output < Config_Start_Speed) {
        if(System_Mode != MODE_PULSE) __HAL_TIM_SET_COMPARE(&htim1, TIM_CHANNEL_1, 0);
        else Motor_SetSpeed(Current_Output);
    } else {
        Motor_SetSpeed(Current_Output);
    }
    
    if(Run_State == 0) {
        HAL_GPIO_WritePin(LED_GEAR_PORT, LED_RED_PIN, GPIO_PIN_RESET); 
        HAL_GPIO_WritePin(LED_GEAR_PORT, LED_GREEN_PIN, GPIO_PIN_SET); 
    } else {
        HAL_GPIO_WritePin(LED_GEAR_PORT, LED_RED_PIN, GPIO_PIN_SET); 
        HAL_GPIO_WritePin(LED_GEAR_PORT, LED_GREEN_PIN, GPIO_PIN_RESET); 
    }
}

// ===============================================
// 任务 2: HMI 管理 (修复返回逻辑)
// ===============================================
void Task_HMI_Manager(void)
{
    int val = 0;
    
    if(hmi_fsm_state == HMI_IDLE)
    {
        if(flag_read_req) {
            flag_read_req = 0;
            Send_To_PC("Read & Return\r\n");
            hmi_fsm_state = HMI_READ_STEP1_TX; 
        }
        else if(flag_just_return) {
            flag_just_return = 0;
            Send_To_PC("Return (Skip Read)\r\n");
            HMI_Switch_Screen(0);
        }
        else {
            HMI_Update_Pulse_Text5(Current_Pulses);
            int32_t display_speed = (Run_State == 2) ? -Current_Output : Current_Output;
            HMI_Update_Speed_Text6(display_speed);
        }
    }
    
    switch(hmi_fsm_state)
    {
        case HMI_READ_STEP1_TX: HMI_Send_Query(1, 4); hmi_wait_timer = HAL_GetTick(); hmi_fsm_state = HMI_READ_STEP1_RX; break;
        case HMI_READ_STEP1_RX: val = HMI_Parse_Rx(4); if(val!=-1){Config_Max_Speed=val;hmi_fsm_state=HMI_READ_STEP2_TX;} else if(HAL_GetTick()-hmi_wait_timer>100)hmi_fsm_state=HMI_READ_STEP2_TX; break;
        case HMI_READ_STEP2_TX: HMI_Send_Query(1, 5); hmi_wait_timer = HAL_GetTick(); hmi_fsm_state = HMI_READ_STEP2_RX; break;
        case HMI_READ_STEP2_RX: val = HMI_Parse_Rx(5); if(val!=-1){Config_Start_Speed=val;hmi_fsm_state=HMI_READ_STEP3_TX;} else if(HAL_GetTick()-hmi_wait_timer>100)hmi_fsm_state=HMI_READ_STEP3_TX; break;
        case HMI_READ_STEP3_TX: HMI_Send_Query(1, 6); hmi_wait_timer = HAL_GetTick(); hmi_fsm_state = HMI_READ_STEP3_RX; break;
        case HMI_READ_STEP3_RX: val = HMI_Parse_Rx(6); if(val!=-1){Config_Accel=val;hmi_fsm_state=HMI_READ_STEP4_TX;} else if(HAL_GetTick()-hmi_wait_timer>100)hmi_fsm_state=HMI_READ_STEP4_TX; break;
        case HMI_READ_STEP4_TX: HMI_Send_Query(1, 3); hmi_wait_timer = HAL_GetTick(); hmi_fsm_state = HMI_READ_STEP4_RX; break;
        case HMI_READ_STEP4_RX: val = HMI_Parse_Rx(3); if(val!=-1){User_Set_Pulses=val;hmi_fsm_state=HMI_READ_DONE;} else if(HAL_GetTick()-hmi_wait_timer>100)hmi_fsm_state=HMI_READ_DONE; break;
        case HMI_READ_DONE:
            if(Config_Max_Speed > 100000) Config_Max_Speed = 100000;
            if(Config_Accel < 1) Config_Accel = 1;
            char log[64]; sprintf(log, "[SET] Spd:%d, Acc:%d\r\n", Config_Max_Speed, Config_Accel); Send_To_PC(log);
            HMI_Switch_Screen(0); 
            hmi_fsm_state = HMI_IDLE;
            break;
        default: break;
    }
}

// ===============================================
// 任务 3: 系统心跳
// ===============================================
void Task_Heartbeat_LED(void) { HAL_GPIO_TogglePin(LED_HEART_PORT, LED_HEART_PIN); }

// ===============================================
// 辅助函数
// ===============================================
void Send_To_PC(char* str) { HAL_UART_Transmit(&huart1, (uint8_t*)str, strlen(str), 100); }
void Motor_SetSpeed(int32_t freq_hz) {
    if (freq_hz < 10) freq_hz = 10; if (freq_hz > 100000) freq_hz = 100000; 
    uint32_t new_arr = (1000000 / freq_hz) - 1;
    __HAL_TIM_SET_AUTORELOAD(&htim1, new_arr); __HAL_TIM_SET_COMPARE(&htim1, TIM_CHANNEL_1, new_arr / 2);
}
void HMI_Send_Query(uint16_t screen_id, uint16_t control_id) {
    uint8_t cmd[12]; memset(RxBuffer, 0, RX_BUF_SIZE); RxCnt = 0;
    cmd[0]=0xEE; cmd[1]=0xB1; cmd[2]=0x11; cmd[3]=(screen_id>>8)&0xFF; cmd[4]=screen_id&0xFF; cmd[5]=(control_id>>8)&0xFF; cmd[6]=control_id&0xFF;
    cmd[7]=0xFF; cmd[8]=0xFC; cmd[9]=0xFF; cmd[10]=0xFF; HAL_UART_Transmit(&huart2, cmd, 11, 50);
}
int HMI_Parse_Rx(uint16_t control_id) {
    for(int i=0; i < RxCnt - 8; i++) {
        if(RxBuffer[i] == 0xEE && RxBuffer[i+1] == 0xB1) { if(RxBuffer[i+6] == (control_id & 0xFF)) return atoi((char*)&RxBuffer[i+8]); }
    } return -1;
}
void HMI_Update_Pulse_Text5(uint32_t val) {
    char str[20]; sprintf(str, "%06lu", (unsigned long)val); int len = strlen(str); uint8_t cmd[32]; int idx = 0;
    cmd[idx++]=0xEE; cmd[idx++]=0xB1; cmd[idx++]=0x10; cmd[idx++]=0x00; cmd[idx++]=0x00; cmd[idx++]=0x00; cmd[idx++]=0x05; cmd[idx++]=0x11; 
    for(int i=0; i<len; i++) cmd[idx++] = str[i]; cmd[idx++]=0xFF; cmd[idx++]=0xFC; cmd[idx++]=0xFF; cmd[idx++]=0xFF; HAL_UART_Transmit(&huart2, cmd, idx, 50);
}
void HMI_Update_Speed_Text6(int32_t val) {
    char str[16]; sprintf(str, "%d", val); int len = strlen(str); uint8_t cmd[32]; int idx = 0;
    cmd[idx++]=0xEE; cmd[idx++]=0xB1; cmd[idx++]=0x10; cmd[idx++]=0x00; cmd[idx++]=0x00; cmd[idx++]=0x00; cmd[idx++]=0x06; cmd[idx++]=0x11; 
    for(int i=0; i<len; i++) cmd[idx++] = str[i]; cmd[idx++]=0xFF; cmd[idx++]=0xFC; cmd[idx++]=0xFF; cmd[idx++]=0xFF; HAL_UART_Transmit(&huart2, cmd, idx, 50);
}
void HMI_Switch_Screen(uint16_t screen_id) {
    uint8_t cmd[10]; cmd[0]=0xEE; cmd[1]=0xB1; cmd[2]=0x00; cmd[3]=(screen_id>>8)&0xFF; cmd[4]=screen_id&0xFF;
    cmd[5]=0xFF; cmd[6]=0xFC; cmd[7]=0xFF; cmd[8]=0xFF; HAL_UART_Transmit(&huart2, cmd, 9, 50);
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
