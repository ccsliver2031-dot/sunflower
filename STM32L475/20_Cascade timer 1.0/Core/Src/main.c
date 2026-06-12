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
 TIM_HandleTypeDef htim3; 
 
 UART_HandleTypeDef huart1; 
 UART_HandleTypeDef huart2; 
 
 /* USER CODE BEGIN PV */ 
 // ========================================== 
 // 1. 调度器与硬件定义 
 // ========================================== 
 #define PERIOD_MOTOR   1      
 #define PERIOD_HMI     20     
 #define PERIOD_HEART   500    
 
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
 // 2. 状态机宏定义 
 // ========================================== 
 
 #define STEP_IDLE    0  // 待机/停止 
 #define STEP_INIT    1  // 初始化 (清零、准备) 
 #define STEP_ACCEL   2  // 加速中 
 #define STEP_CONST   3  // 匀速中 
 #define STEP_DECEL   4  // 减速中 
 
 volatile uint32_t TIM3_Overflow_Count = 0; 
 
 // ========================================== 
 // 3. 全局业务变量 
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
 volatile uint8_t flag_read_req = 0;    
 volatile uint8_t flag_just_return = 0; 
 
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
 
 
 volatile uint8_t  Motor_Step = STEP_IDLE; 
 
 // ========================================== 
 // 4. HMI 状态机 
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
 static void MX_TIM3_Init(void); 
 
 
 
 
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
 uint32_t Get_Real_Pulses(void); // 声明硬件读取函数 
 int32_t Calculate_Dynamic_Accel(int32_t cur, int32_t target, int32_t max_acc); // 声明 S 曲线函数 
 /* USER CODE BEGIN PFP */ 
 
 /* USER CODE END PFP */ 
 
 /* Private user code ---------------------------------------------------------*/ 
 /* USER CODE BEGIN 0 */ 
 
 
 
 
 // === 1. 串口接收中断 === 
 void HAL_UART_RxCpltCallback(UART_HandleTypeDef *huart) 
 { 
     if(huart->Instance == USART2) 
     { 
         uint32_t now = HAL_GetTick(); 
         if(RxCnt < RX_BUF_SIZE - 1) RxBuffer[RxCnt++] = rx_temp_byte; 
 
         // C1: 返回键 
         if(rx_temp_byte == 0xC1) 
         { 
             if(Run_State == 0 && System_Mode == MODE_IDLE && Current_Output == 0) flag_read_req = 1; 
             else flag_just_return = 1; 
         } 
         
         // D2: 脉冲启动 (V33 优化：只切换状态，不做清零运算) 
         else if(rx_temp_byte == 0xD2) 
         { 
             if(Run_State != 0 && System_Mode == MODE_IDLE) 
             { 
                 System_Mode = MODE_PULSE; 
                 flag_throttle = 0;        
                 Last_Active_Dir = Run_State; 
                 
                
                 Motor_Step = STEP_INIT; 
                 
                 Send_To_PC("[D2] Start Init\r\n"); 
             } 
         } 
         
         // D1/D0: 油门 
         else if(rx_temp_byte == 0xD1) {
             flag_throttle = 1;
             System_Mode = MODE_THROTTLE;
             // D1 按下，Run_State 由 HMI 页面逻辑控制，这里仅标记
         }
         else if(rx_temp_byte == 0xD0) {
             flag_throttle = 0;
             // D0 松开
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
   MX_TIM3_Init();
   /* USER CODE BEGIN 2 */
   HAL_UART_Receive_IT(&huart2, &rx_temp_byte, 1);
   HAL_TIM_Base_Start_IT(&htim3); // 启动计数器溢出中断
   /* USER CODE END 2 */
 
   /* Infinite loop */
   /* USER CODE BEGIN WHILE */
   while (1)
   {
     uint32_t now = HAL_GetTick();
     
     // 1. 电机物理控制任务 (高频: 1ms)
     if(now - time_last_motor >= PERIOD_MOTOR) {
         time_last_motor = now;
         Task_Motor_Physics();
     }
     
     // 2. HMI 通信任务 (中频: 20ms)
     if(now - time_last_hmi >= PERIOD_HMI) {
         time_last_hmi = now;
         Task_HMI_Manager();
     }
     
     // 3. 心跳 LED (低频: 500ms)
     if(now - time_last_heart >= PERIOD_HEART) {
         time_last_heart = now;
         Task_Heartbeat_LED();
     }
     
     /* USER CODE END WHILE */
 
     /* USER CODE BEGIN 3 */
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
   RCC_PeriphCLKInitTypeDef PeriphClkInit = {0};
 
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
   PeriphClkInit.PeriphClockSelection = RCC_PERIPHCLK_USART1|RCC_PERIPHCLK_USART2;
   PeriphClkInit.Usart1ClockSelection = RCC_USART1CLKSOURCE_PCLK2;
   PeriphClkInit.Usart2ClockSelection = RCC_USART2CLKSOURCE_PCLK1;
   if (HAL_RCCEx_PeriphCLKConfig(&PeriphClkInit) != HAL_OK)
   {
     Error_Handler();
   }
   /** Configure the main internal regulator output voltage
   */
   if (HAL_PWREx_ControlVoltageScaling(PWR_REGULATOR_VOLTAGE_SCALE1) != HAL_OK)
   {
     Error_Handler();
   }
 }
 
 /* USER CODE BEGIN 4 */
 
 // =========================================================
 // 硬件抽象层实现
 // =========================================================
 
 void Send_To_PC(char* str) {
     HAL_UART_Transmit(&huart1, (uint8_t*)str, strlen(str), 10);
 }
 
 uint32_t Get_Real_Pulses(void) {
     // TIM3 为 16位或32位，假设为16位，需要处理溢出
     // 当前脉冲 = 溢出次数 * 65536 + 当前计数值
     return (TIM3_Overflow_Count << 16) + __HAL_TIM_GET_COUNTER(&htim3);
 }
 
 void Motor_SetSpeed(int32_t freq_hz) {
     if(freq_hz == 0) {
         HAL_TIM_PWM_Stop(&htim1, TIM_CHANNEL_1);
         return;
     }
     
     // 假设 TIM1 时钟为 80MHz
     // PSC + 1 = 80 => 1MHz 计数频率 (1us 精度)
     // ARR = 1,000,000 / freq - 1
     // Pulse = (ARR+1) / 2
     
     uint32_t clock_freq = 80000000; 
     uint32_t psc = 79; // 1MHz
     uint32_t arr = 0;
     
     if(freq_hz > 0) {
         arr = (1000000 / freq_hz) - 1;
     } else {
         // 负数处理？通常传入绝对值
         arr = (1000000 / abs(freq_hz)) - 1;
     }
     
     __HAL_TIM_SET_PRESCALER(&htim1, psc);
     __HAL_TIM_SET_AUTORELOAD(&htim1, arr);
     __HAL_TIM_SET_COMPARE(&htim1, TIM_CHANNEL_1, (arr + 1) / 2);
     
     HAL_TIM_PWM_Start(&htim1, TIM_CHANNEL_1);
 }
 
 // =========================================================
 // 核心物理控制任务
 // =========================================================
 void Task_Motor_Physics(void) {
     // 1. 读取当前脉冲数
     Current_Pulses = Get_Real_Pulses();
     
     // 2. 根据模式处理
     if(System_Mode == MODE_IDLE) {
         Motor_SetSpeed(0);
         Current_Output = 0;
         return;
     }
     
     if(System_Mode == MODE_THROTTLE) {
         // 油门模式：直接根据 Run_State (方向) 和 Config_Max_Speed 控制
         // 简单实现：按下即加速到最大速度
         if(flag_throttle) {
             if(Current_Output < Config_Max_Speed) Current_Output += Config_Accel;
             if(Current_Output > Config_Max_Speed) Current_Output = Config_Max_Speed;
         } else {
             if(Current_Output > 0) Current_Output -= Config_Accel * 2; // 快速减速
             if(Current_Output < 0) Current_Output = 0;
         }
         
         // 方向控制
         if(Run_State == 1) HAL_GPIO_WritePin(DIR_PORT, DIR_PIN, GPIO_PIN_SET);
         else HAL_GPIO_WritePin(DIR_PORT, DIR_PIN, GPIO_PIN_RESET);
         
         Motor_SetSpeed(Current_Output);
         return;
     }
     
     if(System_Mode == MODE_PULSE) {
         // 定长脉冲模式状态机
         switch(Motor_Step) {
             case STEP_INIT:
                 __HAL_TIM_SET_COUNTER(&htim3, 0);
                 TIM3_Overflow_Count = 0;
                 Current_Pulses = 0;
                 Current_Output = Config_Start_Speed;
                 
                 // 设置方向
                 if(Last_Active_Dir == 1) HAL_GPIO_WritePin(DIR_PORT, DIR_PIN, GPIO_PIN_SET);
                 else HAL_GPIO_WritePin(DIR_PORT, DIR_PIN, GPIO_PIN_RESET);
                 
                 Motor_Step = STEP_ACCEL;
                 Real_Accel_Dist = 0;
                 break;
                 
             case STEP_ACCEL:
                 Current_Output += Config_Accel;
                 if(Current_Output >= Config_Max_Speed) {
                     Current_Output = Config_Max_Speed;
                     Real_Accel_Dist = Current_Pulses; // 记录加速距离
                     Motor_Step = STEP_CONST;
                     
                     // 计算减速点
                     // 如果总距离 < 2 * 加速距离，则没有匀速段，此时是三角形速度曲线
                     // 这里简化处理：减速点 = 总距离 - 加速距离
                     Decel_Trigger_Point = User_Set_Pulses - Real_Accel_Dist;
                 }
                 
                 // 检查是否过半（针对短距离）
                 if(Current_Pulses >= User_Set_Pulses / 2) {
                     Real_Accel_Dist = Current_Pulses;
                     Motor_Step = STEP_DECEL; // 直接进入减速
                     Decel_Trigger_Point = Current_Pulses; // 立即减速
                 }
                 break;
                 
             case STEP_CONST:
                 if(Current_Pulses >= Decel_Trigger_Point) {
                     Motor_Step = STEP_DECEL;
                 }
                 break;
                 
             case STEP_DECEL:
                 Current_Output -= Config_Accel;
                 if(Current_Output <= Config_Start_Speed) {
                     Current_Output = Config_Start_Speed;
                 }
                 
                 if(Current_Pulses >= User_Set_Pulses) {
                     Current_Output = 0;
                     System_Mode = MODE_IDLE;
                     Motor_Step = STEP_IDLE;
                     Send_To_PC("[Auto] Done\r\n");
                 }
                 break;
         }
         Motor_SetSpeed(Current_Output);
     }
 }
 
 void Task_Heartbeat_LED(void) {
     HAL_GPIO_TogglePin(LED_HEART_PORT, LED_HEART_PIN);
 }
 
 void Task_HMI_Manager(void) {
     // 简单的 HMI 状态机处理，例如定期刷新数据
     if(hmi_fsm_state == HMI_IDLE) {
         // 可以在这里发送当前速度或脉冲给 HMI
         // HMI_Update_Pulse_Text5(Current_Pulses);
     }
     
     // 处理 flag_read_req 等请求
     if(flag_read_req) {
         flag_read_req = 0;
         // 发送参数读取请求给 HMI
     }
 }
 
 // =========================================================
 // 初始化函数占位符
 // =========================================================
 static void MX_TIM1_Init(void) {
     // 配置 PWM 输出 CH1
     TIM_ClockConfigTypeDef sClockSourceConfig = {0};
     TIM_MasterConfigTypeDef sMasterConfig = {0};
     TIM_OC_InitTypeDef sConfigOC = {0};
     TIM_BreakDeadTimeConfigTypeDef sBreakDeadTimeConfig = {0};

     htim1.Instance = TIM1;
     htim1.Init.Prescaler = 79;
     htim1.Init.CounterMode = TIM_COUNTERMODE_UP;
     htim1.Init.Period = 1000;
     htim1.Init.ClockDivision = TIM_CLOCKDIVISION_DIV1;
     htim1.Init.RepetitionCounter = 0;
     htim1.Init.AutoReloadPreload = TIM_AUTORELOAD_PRELOAD_DISABLE;
     HAL_TIM_Base_Init(&htim1);
     
     sClockSourceConfig.ClockSource = TIM_CLOCKSOURCE_INTERNAL;
     HAL_TIM_ConfigClockSource(&htim1, &sClockSourceConfig);
     HAL_TIM_PWM_Init(&htim1);
     
     sConfigOC.OCMode = TIM_OCMODE_PWM1;
     sConfigOC.Pulse = 500;
     sConfigOC.OCPolarity = TIM_OCPOLARITY_HIGH;
     sConfigOC.OCNPolarity = TIM_OCNPOLARITY_HIGH;
     sConfigOC.OCFastMode = TIM_OCFAST_DISABLE;
     sConfigOC.OCIdleState = TIM_OCIDLESTATE_RESET;
     sConfigOC.OCNIdleState = TIM_OCNIDLESTATE_RESET;
     HAL_TIM_PWM_ConfigChannel(&htim1, &sConfigOC, TIM_CHANNEL_1);
 }
 
 static void MX_TIM3_Init(void) {
     // 配置为外部时钟计数或简单的定时器
     TIM_ClockConfigTypeDef sClockSourceConfig = {0};
     TIM_MasterConfigTypeDef sMasterConfig = {0};

     htim3.Instance = TIM3;
     htim3.Init.Prescaler = 0;
     htim3.Init.CounterMode = TIM_COUNTERMODE_UP;
     htim3.Init.Period = 65535;
     htim3.Init.ClockDivision = TIM_CLOCKDIVISION_DIV1;
     htim3.Init.AutoReloadPreload = TIM_AUTORELOAD_PRELOAD_DISABLE;
     HAL_TIM_Base_Init(&htim3);
     
     // 假设使用 ETR 计数模式 2
     sClockSourceConfig.ClockSource = TIM_CLOCKSOURCE_ETRMODE2;
     sClockSourceConfig.ClockPolarity = TIM_CLOCKPOLARITY_NONINVERTED;
     sClockSourceConfig.ClockPrescaler = TIM_CLOCKPRESCALER_DIV1;
     sClockSourceConfig.ClockFilter = 0;
     HAL_TIM_ConfigClockSource(&htim3, &sClockSourceConfig);
 }
 
 static void MX_USART1_UART_Init(void) {
     huart1.Instance = USART1;
     huart1.Init.BaudRate = 115200;
     huart1.Init.WordLength = UART_WORDLENGTH_8B;
     huart1.Init.StopBits = UART_STOPBITS_1;
     huart1.Init.Parity = UART_PARITY_NONE;
     huart1.Init.Mode = UART_MODE_TX_RX;
     huart1.Init.HwFlowCtl = UART_HWCONTROL_NONE;
     huart1.Init.OverSampling = UART_OVERSAMPLING_16;
     HAL_UART_Init(&huart1);
 }
 
 static void MX_USART2_UART_Init(void) {
     huart2.Instance = USART2;
     huart2.Init.BaudRate = 9600; // HMI 通常波特率
     huart2.Init.WordLength = UART_WORDLENGTH_8B;
     huart2.Init.StopBits = UART_STOPBITS_1;
     huart2.Init.Parity = UART_PARITY_NONE;
     huart2.Init.Mode = UART_MODE_TX_RX;
     huart2.Init.HwFlowCtl = UART_HWCONTROL_NONE;
     huart2.Init.OverSampling = UART_OVERSAMPLING_16;
     HAL_UART_Init(&huart2);
 }
 
 static void MX_GPIO_Init(void) {
     GPIO_InitTypeDef GPIO_InitStruct = {0};
 
     /* GPIO Ports Clock Enable */
     __HAL_RCC_GPIOC_CLK_ENABLE();
     __HAL_RCC_GPIOA_CLK_ENABLE();
     __HAL_RCC_GPIOB_CLK_ENABLE();
     __HAL_RCC_GPIOE_CLK_ENABLE();
 
     /*Configure GPIO pin Output Level */
     HAL_GPIO_WritePin(DIR_PORT, DIR_PIN, GPIO_PIN_RESET);
     HAL_GPIO_WritePin(LED_HEART_PORT, LED_HEART_PIN, GPIO_PIN_RESET);
     HAL_GPIO_WritePin(LED_GEAR_PORT, LED_RED_PIN|LED_GREEN_PIN, GPIO_PIN_RESET);
 
     /*Configure GPIO pins */
     GPIO_InitStruct.Pin = DIR_PIN;
     GPIO_InitStruct.Mode = GPIO_MODE_OUTPUT_PP;
     GPIO_InitStruct.Pull = GPIO_NOPULL;
     GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_LOW;
     HAL_GPIO_Init(DIR_PORT, &GPIO_InitStruct);
     
     GPIO_InitStruct.Pin = LED_HEART_PIN;
     GPIO_InitStruct.Mode = GPIO_MODE_OUTPUT_PP;
     GPIO_InitStruct.Pull = GPIO_NOPULL;
     GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_LOW;
     HAL_GPIO_Init(LED_HEART_PORT, &GPIO_InitStruct);
     
     GPIO_InitStruct.Pin = LED_RED_PIN|LED_GREEN_PIN;
     GPIO_InitStruct.Mode = GPIO_MODE_OUTPUT_PP;
     GPIO_InitStruct.Pull = GPIO_NOPULL;
     GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_LOW;
     HAL_GPIO_Init(LED_GEAR_PORT, &GPIO_InitStruct);
 }
 
 void Error_Handler(void)
 {
   __disable_irq();
   while (1)
   {
   }
 }
 
 // TIM3 溢出中断回调
 void HAL_TIM_PeriodElapsedCallback(TIM_HandleTypeDef *htim) {
     if(htim->Instance == TIM3) {
         TIM3_Overflow_Count++;
     }
 }
 
 /* USER CODE END 4 */