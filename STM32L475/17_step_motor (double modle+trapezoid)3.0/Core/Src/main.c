/* USER CODE BEGIN Header */
/**
  * @file           : main.c
  * @brief          : 步进电机双模控制 V17 (带速换挡锁死版)
  * @logic          : 只要速度不为0，严禁切换档位 (保护电机和机械结构)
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
// 1. 系统模式定义
// ==========================================
#define MODE_IDLE       0
#define MODE_THROTTLE   1  // 油门模式
#define MODE_PULSE      2  // 脉冲模式

volatile uint8_t System_Mode = MODE_IDLE;

// ==========================================
// 2. 硬件与标志位
// ==========================================
#define DIR_PORT        GPIOB
#define DIR_PIN         GPIO_PIN_9
#define LED_RED_PORT    GPIOE
#define LED_RED_PIN     GPIO_PIN_7
#define LED_GREEN_PORT  GPIOE
#define LED_GREEN_PIN   GPIO_PIN_8

#define RX_BUF_SIZE 256
uint8_t RxBuffer[RX_BUF_SIZE];  
volatile uint16_t RxCnt = 0;    
uint8_t rx_temp_byte;            

// 标志位
volatile uint8_t flag_throttle = 0; // 0=松, 1=踩
volatile uint8_t flag_read_config = 0; 
volatile uint8_t Run_State = 0;     // 档位: 0=空挡, 1=前进, 2=后退
volatile uint32_t Last_Cmd_Time = 0;
volatile uint32_t CoolDown_Limit = 300;

// ==========================================
// 3. 运动参数
// ==========================================
int32_t Config_Max_Speed   = 2000;    // 默认安全值
int32_t Config_Start_Speed = 150;     
int32_t Config_Accel       = 20;      
uint32_t User_Set_Pulses   = 100000;  

// ==========================================
// 4. 运行时变量
// ==========================================
int32_t Current_Output = 0;   
int32_t Real_Target = 0;      
uint8_t Last_Active_Dir = 1;

// V6 脉冲模式变量
volatile uint32_t Current_Pulses = 0; 
uint32_t Real_Accel_Dist = 0;
uint32_t Decel_Trigger_Point = 0;
uint8_t  Pulse_Run_State = 0; 

/* USER CODE END PV */

/* Private function prototypes -----------------------------------------------*/
void SystemClock_Config(void);
static void MX_GPIO_Init(void);
static void MX_TIM1_Init(void);
static void MX_USART1_UART_Init(void);
static void MX_USART2_UART_Init(void);
void Send_To_PC(char* str);
void Motor_SetSpeed(int32_t freq_hz);
void HMI_Switch_Screen(uint16_t screen_id);
void HMI_Update_Pulse_Text5(uint32_t val);
void HMI_Update_Speed_Text6(int32_t val);
int HMI_Read_Value(uint16_t screen_id, uint16_t control_id);

/* USER CODE BEGIN 0 */

// === 1. 串口接收中断 ===
void HAL_UART_RxCpltCallback(UART_HandleTypeDef *huart)
{
    if(huart->Instance == USART2)
    {
        uint32_t now = HAL_GetTick();
        if(RxCnt < RX_BUF_SIZE - 1) RxBuffer[RxCnt++] = rx_temp_byte;

        // --- C1: 读取参数 ---
        if(rx_temp_byte == 0xC1) {
            flag_read_config = 1; 
        }
        
        // --- D2: 脉冲模式启动 (按键 7) ---
        else if(rx_temp_byte == 0xD2) 
        {
            if(Run_State != 0 && System_Mode == MODE_IDLE)
            {
                System_Mode = MODE_PULSE;
                Current_Pulses = 0;       
                Pulse_Run_State = 0;      
                flag_throttle = 0;        
                Last_Active_Dir = Run_State; 
                Send_To_PC("[D2] Pulse Start\r\n");
            }
        }
        
        // --- D1/D0: 油门控制 (按键 3) ---
        else if(rx_temp_byte == 0xD1) // 按下
        { 
            if(Run_State != 0 && System_Mode != MODE_PULSE) {
                flag_throttle = 1; 
                System_Mode = MODE_THROTTLE;
            }
        }
        else if(rx_temp_byte == 0xD0) // 松开
        { 
            flag_throttle = 0; 
        }

        // --- A1/A2: 换挡逻辑 (V17核心修改: 速度锁死) ---
        // 只有当 (速度为0) 且 (不在脉冲模式) 且 (冷却时间够) 时，才允许换挡
        if(Current_Output == 0 && System_Mode != MODE_PULSE && (now - Last_Cmd_Time > CoolDown_Limit))
        {
            if(rx_temp_byte == 0xA1) { // 前进
                flag_throttle = 0; 
                System_Mode = MODE_IDLE; 
                
                if(Run_State == 0) Run_State = 1;      
                else if(Run_State == 1) Run_State = 0; 
                
                Last_Cmd_Time = now; CoolDown_Limit=500; 
                Send_To_PC("[Gear] Shift OK\r\n");
            }
            else if(rx_temp_byte == 0xA2) { // 后退
                flag_throttle = 0; 
                System_Mode = MODE_IDLE; 
                
                if(Run_State == 0) Run_State = 2;      
                else if(Run_State == 2) Run_State = 0; 
                
                Last_Cmd_Time = now; CoolDown_Limit=500; 
                Send_To_PC("[Gear] Shift OK\r\n");
            }
        }
        else if (rx_temp_byte == 0xA1 || rx_temp_byte == 0xA2)
        {
            // 如果速度不为0时按了换挡，拒绝并打印提示
            if(Current_Output > 0) Send_To_PC("[Gear] Blocked! Speed > 0\r\n");
        }
        
        HAL_UART_Receive_IT(&huart2, &rx_temp_byte, 1);
    }
}

// === 2. 定时器中断 ===
void HAL_TIM_PeriodElapsedCallback(TIM_HandleTypeDef *htim)
{
    if(htim->Instance == TIM1)
    {
        if(System_Mode == MODE_PULSE)
        {
            Current_Pulses++;
            if(Current_Pulses >= User_Set_Pulses)
            {
                __HAL_TIM_SET_COMPARE(&htim1, TIM_CHANNEL_1, 0); 
                System_Mode = MODE_IDLE; 
                Current_Output = 0;
            }
        }
    }
}

// === 3. 辅助函数 ===
void Send_To_PC(char* str) {
    HAL_UART_Transmit(&huart1, (uint8_t*)str, strlen(str), 100);
}

void Motor_SetSpeed(int32_t freq_hz) {
    if (freq_hz < 10) freq_hz = 10; 
    if (freq_hz > 100000) freq_hz = 100000; 
    uint32_t new_arr = (1000000 / freq_hz) - 1;
    __HAL_TIM_SET_AUTORELOAD(&htim1, new_arr);
    __HAL_TIM_SET_COMPARE(&htim1, TIM_CHANNEL_1, new_arr / 2);
}

// ID 5: 脉冲显示
void HMI_Update_Pulse_Text5(uint32_t val)
{
    char str_val[16];
    sprintf(str_val, "%u", (unsigned int)val); 
    int len = strlen(str_val);
    uint8_t cmd[32]; int idx = 0;
    cmd[idx++] = 0xEE; cmd[idx++] = 0xB1; cmd[idx++] = 0x10; 
    cmd[idx++] = 0x00; cmd[idx++] = 0x00; 
    cmd[idx++] = 0x00; cmd[idx++] = 0x05; 
    cmd[idx++] = 0x11; 
    for(int i=0; i<len; i++) { cmd[idx++] = str_val[i]; }
    cmd[idx++] = 0xFF; cmd[idx++] = 0xFC; cmd[idx++] = 0xFF; cmd[idx++] = 0xFF;
    HAL_UART_Transmit(&huart2, cmd, idx, 50);
}

// ID 6: 速度显示
void HMI_Update_Speed_Text6(int32_t val)
{
    char str_val[16];
    sprintf(str_val, "%d", val); 
    int len = strlen(str_val);
    uint8_t cmd[32]; int idx = 0;
    cmd[idx++] = 0xEE; cmd[idx++] = 0xB1; cmd[idx++] = 0x10; 
    cmd[idx++] = 0x00; cmd[idx++] = 0x00; 
    cmd[idx++] = 0x00; cmd[idx++] = 0x06; 
    cmd[idx++] = 0x11; 
    for(int i=0; i<len; i++) { cmd[idx++] = str_val[i]; }
    cmd[idx++] = 0xFF; cmd[idx++] = 0xFC; cmd[idx++] = 0xFF; cmd[idx++] = 0xFF;
    HAL_UART_Transmit(&huart2, cmd, idx, 50);
}

int HMI_Read_Value(uint16_t screen_id, uint16_t control_id) {
    uint8_t cmd_buf[12];
    memset(RxBuffer, 0, RX_BUF_SIZE);
    RxCnt = 0;  
    cmd_buf[0]=0xEE; cmd_buf[1]=0xB1; cmd_buf[2]=0x11;
    cmd_buf[3]=(screen_id>>8)&0xFF; cmd_buf[4]=screen_id&0xFF;
    cmd_buf[5]=(control_id>>8)&0xFF; cmd_buf[6]=control_id&0xFF;
    cmd_buf[7]=0xFF; cmd_buf[8]=0xFC; cmd_buf[9]=0xFF; cmd_buf[10]=0xFF;
    HAL_UART_Transmit(&huart2, cmd_buf, 11, 50);
    HAL_Delay(100); 
    for(int i=0; i < RxCnt - 8; i++) {
        if(RxBuffer[i] == 0xEE && RxBuffer[i+1] == 0xB1) {
             if(RxBuffer[i+6] == (control_id & 0xFF)) {
                  return atoi((char*)&RxBuffer[i+8]); 
             }
        }
    }
    return -1; 
}

void HMI_Switch_Screen(uint16_t screen_id) {
    uint8_t cmd_buf[10];
    cmd_buf[0]=0xEE; cmd_buf[1]=0xB1; cmd_buf[2]=0x00; 
    cmd_buf[3]=(screen_id>>8)&0xFF; cmd_buf[4]=screen_id&0xFF;
    cmd_buf[5]=0xFF; cmd_buf[6]=0xFC; cmd_buf[7]=0xFF; cmd_buf[8]=0xFF;
    HAL_UART_Transmit(&huart2, cmd_buf, 9, 50);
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

  Send_To_PC("=== System V17 (Speed Lock) Ready ===\r\n");

  uint32_t speed_refresh_timer = 0;
  int temp_val = 0;
  
  Run_State = 0;
  flag_throttle = 0;
  System_Mode = MODE_IDLE;
  /* USER CODE END 2 */

  /* USER CODE BEGIN WHILE */
  while (1)
  {
    /* USER CODE END WHILE */

    /* USER CODE BEGIN 3 */

    // 1. 读参数
    if(flag_read_config == 1)
    {
        flag_read_config = 0;
        Send_To_PC("Read Params...\r\n");
        // 只有速度为0且空挡才能读写（最安全）
        uint8_t can_update = (Run_State == 0 && System_Mode == MODE_IDLE && Current_Output == 0);

        if(can_update) 
        {
            temp_val = HMI_Read_Value(1, 4); if(temp_val != -1) Config_Max_Speed = temp_val;
            HAL_Delay(50); 
            temp_val = HMI_Read_Value(1, 5); if(temp_val != -1) Config_Start_Speed = temp_val;
            HAL_Delay(50);
            temp_val = HMI_Read_Value(1, 6); if(temp_val != -1) Config_Accel = temp_val;
            HAL_Delay(50);
            temp_val = HMI_Read_Value(1, 3); if(temp_val != -1) User_Set_Pulses = temp_val;
            HAL_Delay(50);

            if(Config_Max_Speed > 100000) Config_Max_Speed = 100000;
            if(Config_Accel < 1) Config_Accel = 1;
            if(User_Set_Pulses < 100) User_Set_Pulses = 100;

            char log[64];
            sprintf(log, "[SET] Max:%d, Start:%d, Acc:%d, Pulse:%u\r\n", 
                    Config_Max_Speed, Config_Start_Speed, Config_Accel, (unsigned int)User_Set_Pulses);
            Send_To_PC(log);
        }
        else {
            Send_To_PC("Err: Stop First!\r\n");
        }
        HMI_Switch_Screen(0);
        Send_To_PC("OK.\r\n");
    }

    // ========================================================
    // 2. 运动控制逻辑
    // ========================================================
    
    // --- 情况 A: 脉冲模式 ---
    if(System_Mode == MODE_PULSE)
    {
        if(Pulse_Run_State == 0) {
            Pulse_Run_State = 1; 
            Current_Output = Config_Start_Speed;
        }
        
        if(Pulse_Run_State == 1) // Accel
        {
            if (Current_Output < Config_Max_Speed) Current_Output += Config_Accel;
            if (Current_Output > Config_Max_Speed) Current_Output = Config_Max_Speed;

            if (Current_Pulses >= User_Set_Pulses / 2) {
                Pulse_Run_State = 3; 
            }
            else if (Current_Output >= Config_Max_Speed) {
                Pulse_Run_State = 2; 
                Real_Accel_Dist = Current_Pulses;
                if(User_Set_Pulses > (Real_Accel_Dist + 300))
                    Decel_Trigger_Point = User_Set_Pulses - Real_Accel_Dist - 300;
                else
                    Decel_Trigger_Point = Current_Pulses;
            }
        }
        else if(Pulse_Run_State == 2) // Flat
        {
            Current_Output = Config_Max_Speed;
            if(Current_Pulses >= Decel_Trigger_Point) Pulse_Run_State = 3;
        }
        else if(Pulse_Run_State == 3) // Decel
        {
            if (Current_Output > Config_Start_Speed) Current_Output -= Config_Accel;
            if (Current_Output < Config_Start_Speed) Current_Output = Config_Start_Speed;
        }
        
        Last_Active_Dir = Run_State;
    }
    
    // --- 情况 B: 油门/减速逻辑 ---
    else 
    {
        // 1. 目标设定：只有 (挂了档) AND (踩油门) AND (是油门模式) 才加速
        if (Run_State != 0 && flag_throttle == 1 && System_Mode == MODE_THROTTLE) {
            Real_Target = Config_Max_Speed;
            Last_Active_Dir = Run_State; 
            if(Current_Output == 0 && Config_Start_Speed > 0) 
                Current_Output = Config_Start_Speed;
        } 
        else {
            // 其他所有情况（松油门、换空挡、误触等） -> 目标一律为0（减速）
            Real_Target = 0; 
        }

        // 2. 加减速执行
        if (Current_Output < Real_Target) {
            Current_Output += Config_Accel; 
            if (Current_Output > Real_Target) Current_Output = Real_Target;
        }
        else if (Current_Output > Real_Target) {
            Current_Output -= Config_Accel;
            if (Current_Output < Real_Target) Current_Output = Real_Target;
        }
        
        // 3. 停稳清理
        if(Current_Output < Config_Start_Speed && Real_Target == 0) {
            Current_Output = 0;
            if(flag_throttle == 0 && System_Mode == MODE_THROTTLE) System_Mode = MODE_IDLE; 
        }
    }

    // 3. 驱动层
    uint8_t effective_dir = 0;
    
    // 如果切空挡，立刻切断动力 (符合机械直觉)
    // 但因为有上面的"速度锁死"，实际上此时 Run_State 只能是 1 或 2，直到速度减为0
    if(Current_Output > 0 && Run_State != 0) effective_dir = Last_Active_Dir;
    else effective_dir = 0;

    if(effective_dir == 1) HAL_GPIO_WritePin(DIR_PORT, DIR_PIN, GPIO_PIN_SET);
    else if(effective_dir == 2) HAL_GPIO_WritePin(DIR_PORT, DIR_PIN, GPIO_PIN_RESET);
    
    if(effective_dir == 0 || Current_Output < Config_Start_Speed) {
        if(System_Mode != MODE_PULSE) __HAL_TIM_SET_COMPARE(&htim1, TIM_CHANNEL_1, 0);
        else Motor_SetSpeed(Current_Output);
    }
    else {
        Motor_SetSpeed(Current_Output);
    }
    
    // LED逻辑
    if(Run_State == 0) {
        HAL_GPIO_WritePin(LED_RED_PORT, LED_RED_PIN, GPIO_PIN_RESET); 
        HAL_GPIO_WritePin(LED_GREEN_PORT, LED_GREEN_PIN, GPIO_PIN_SET); 
    } else {
        HAL_GPIO_WritePin(LED_RED_PORT, LED_RED_PIN, GPIO_PIN_SET); 
        HAL_GPIO_WritePin(LED_GREEN_PORT, LED_GREEN_PIN, GPIO_PIN_RESET); 
    }

    // 4. 屏幕刷新
    if(HAL_GetTick() - speed_refresh_timer > 150)
    {
        if(flag_read_config == 0) 
        {
            HMI_Update_Pulse_Text5(Current_Pulses);
            HAL_Delay(5); 
            int32_t display_speed = (Run_State == 2) ? -Current_Output : Current_Output;
            HMI_Update_Speed_Text6(display_speed);
        }
        speed_refresh_timer = HAL_GetTick();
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
