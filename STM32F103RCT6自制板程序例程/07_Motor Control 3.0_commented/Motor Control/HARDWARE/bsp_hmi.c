/**
 * @file    bsp_hmi.c
 * @brief   HMI 串口屏通信模块
 *
 * 核心功能：
 *   - UART4 DMA 接收 → 环形缓冲区（ISR 中写入）
 *   - UART2 DMA 发送（485 方向引脚 PB4 永远拉高=发送）
 *   - 单字节控制指令解析（ISR 中直接置标志位）
 *   - 表驱动参数读取状态机（逐个查询屏幕控件值）
 *   - 主页数据刷新（速度、脉冲实时显示）
 *
 * HMI 指令协议：
 *   0xC1/C2/C3 = M1/M2/M3 参数保存确认
 *   0xD1/D2    = 油门松开/按下
 *   0xD3       = 脉冲模式启动
 *   0xF1~F6    = M1~M3 正转/反转方向设定
 *
 * 调用关系：task1(10ms) → Task_HMI_Manager()
 */
#include "bsp_hmi.h"
#include "bsp_motor.h"
#include "bsp_hw.h"
#include "usart.h"
#include <string.h>
#include <stdio.h>
#include <stdarg.h>
#include <stdlib.h>
#include "bsp_uart.h"

// ==========================================
// 接收缓冲区
// ==========================================
uint8_t  hmi_rx_buf[HMI_RX_BUF_SIZE];
uint16_t hmi_rx_len = 0;
volatile uint8_t hmi_rx_flag = 0;
static uint8_t hmi_dma_buf[HMI_RX_BUF_SIZE];  // DMA接收缓冲区

// ==========================================
// 电机配置参数（默认值）
// ==========================================
MotorConfig_t M1_Config = {18000, 150, 20, 16000};
MotorConfig_t M2_Config = {18000, 150, 20, 16000};
MotorConfig_t M3_Config = {18000, 150, 20, 16000};

// ==========================================
// 业务标志位
// ==========================================
volatile uint8_t flag_throttle   = 0;
volatile uint8_t flag_pulse_run  = 0;
volatile uint8_t flag_read_m1    = 0;
volatile uint8_t flag_read_m2    = 0;
volatile uint8_t flag_read_m3    = 0;

// ==========================================
// 参数读取表（三个电机各一份）
// ==========================================
static const ParamReadItem_t M1_ParamTable[] = {
    {1, 3, NULL, 1},  // 脉冲数   → M1_Config.set_pulses
    {1, 4, NULL, 0},  // 电机频率 → M1_Config.max_speed
    {1, 5, NULL, 0},  // 起步速度 → M1_Config.start_speed
    {1, 6, NULL, 0},  // 加速度   → M1_Config.accel
};
static const ParamReadItem_t M2_ParamTable[] = {
    {2, 3, NULL, 1},
    {2, 4, NULL, 0},
    {2, 5, NULL, 0},
    {2, 6, NULL, 0},
};
static const ParamReadItem_t M3_ParamTable[] = {
    {3, 3, NULL, 1},
    {3, 4, NULL, 0},
    {3, 5, NULL, 0},
    {3, 6, NULL, 0},
};

// 运行时参数表（需要填入实际指针，const表无法存非const指针）
static ParamReadItem_t runtime_table[4];
static ParamReader_t param_reader = {0};

// 当前正在读取的电机配置指针
static MotorConfig_t *current_cfg = NULL;

// ==========================================
// 内部函数声明
// ==========================================
static void HMI_Send_Query(uint16_t screen_id, uint16_t control_id);
static int  HMI_Parse_Response(uint16_t control_id);
static void ParamReader_Start(const ParamReadItem_t *tmpl, MotorConfig_t *cfg);
static void ParamReader_Run(void);
static void Param_Validate(MotorConfig_t *cfg);

// ==========================================
// 1. 初始化双向 485 与 DMA 接收
// ==========================================
void HMI_Init(void)
{
    // 提高中断优先级，防止 TC 中断被阻塞
    HAL_NVIC_SetPriority(DMA1_Channel7_IRQn, 1, 0);  // DMA TX 优先级提高
    HAL_NVIC_SetPriority(USART2_IRQn, 1, 0);          // USART2 优先级提高

    // 强制锁死 485 芯片方向
    HW_GPIO_Write(GPIOB, GPIO_PIN_4, HW_GPIO_HIGH);   // PB4: UART2 永远发送
    HW_GPIO_Write(GPIOB, GPIO_PIN_5, HW_GPIO_HIGH);   // PB5: UART5 永远发送（从站备用）
    HW_GPIO_Write(GPIOB, GPIO_PIN_6, HW_GPIO_LOW);    // PB6: UART4 永远接收

    // 启动UART4 DMA接收
    HAL_UARTEx_ReceiveToIdle_DMA(&huart4, hmi_dma_buf, HMI_RX_BUF_SIZE);
    __HAL_DMA_DISABLE_IT(huart4.hdmarx, DMA_IT_HT);
}

// ==========================================
// 2. 底层发送（UART2 DMA 队列发送）
// ==========================================
#define HMI_TX_QUEUE_SIZE  8   // 队列深度
#define HMI_TX_FRAME_SIZE  32  // 每帧最大字节

static uint8_t hmi_tx_buf[64];  // DMA 发送缓冲区

// 发送队列
static uint8_t  tx_queue[HMI_TX_QUEUE_SIZE][HMI_TX_FRAME_SIZE];
static uint16_t tx_queue_len[HMI_TX_QUEUE_SIZE];
static volatile uint8_t tx_queue_head = 0;  // 队列头（写入位置）
static volatile uint8_t tx_queue_tail = 0;  // 队列尾（读取位置）
static volatile uint8_t tx_sending = 0;     // 正在发送标志

// 尝试从队列取一帧发送
static void HMI_Try_Send(void)
{
    if (tx_sending) return;  // 正在发送，不取新数据
    if (tx_queue_head == tx_queue_tail) return;  // 队列空

    // 从队列取一帧
    uint8_t idx = tx_queue_tail;
    uint16_t len = tx_queue_len[idx];
    memcpy(hmi_tx_buf, tx_queue[idx], len);

    tx_sending = 1;
    HAL_UART_Transmit_DMA(&huart2, hmi_tx_buf, len);

    // 更新队列尾
    tx_queue_tail = (tx_queue_tail + 1) % HMI_TX_QUEUE_SIZE;
}

// DMA 发送完成回调
void HAL_UART_TxCpltCallback(UART_HandleTypeDef *huart)
{
    if (huart->Instance == USART2)
    {
        tx_sending = 0;  // 清除发送标志
        HMI_Try_Send();  // 尝试发送下一帧
    }
}

void HMI_Send_Cmd(uint8_t *cmd, uint16_t len)
{
    if (len > HMI_TX_FRAME_SIZE) len = HMI_TX_FRAME_SIZE;

    // 检查队列是否满
    uint8_t next_head = (tx_queue_head + 1) % HMI_TX_QUEUE_SIZE;
    if (next_head == tx_queue_tail) return;  // 队列满，丢弃

    // 数据入队
    memcpy(tx_queue[tx_queue_head], cmd, len);
    tx_queue_len[tx_queue_head] = len;
    tx_queue_head = next_head;

    // 尝试发送
    HMI_Try_Send();
}

// ==========================================
// 3.【核心】DMA 空闲中断回调
//    收到数据 → 拷入环形缓冲区 → 更新写指针
//
// 处理流程：
//   1. 重新开启 DMA 接收（连续接收不丢数据）
//   2. 数据拷入 uart0_rxd_buf 环形缓冲区
//   3. 单字节指令（Size==1）直接在 ISR 中置标志位
//      多字节数据由主循环 ParamReader_Run() 读取
// ==========================================

void HAL_UARTEx_RxEventCallback(UART_HandleTypeDef *huart, uint16_t Size)
{
    if (huart->Instance == UART4)
    {
        // 重新开启DMA接收
        HAL_UARTEx_ReceiveToIdle_DMA(&huart4, hmi_dma_buf, HMI_RX_BUF_SIZE);
        __HAL_DMA_DISABLE_IT(huart4.hdmarx, DMA_IT_HT);

        // 拷入环形缓冲区，更新写指针
        for (uint16_t i = 0; i < Size; i++)
        {
            uart0_rxd_buf[uart0_wr_index++] = hmi_dma_buf[i];
            if (uart0_wr_index >= UART0_RXD_SIZE)
                uart0_wr_index = 0;
        }

        // --- 单字节控制指令（在 ISR 中直接处理） ---
        if (Size == 1)
        {
            uint8_t cmd = hmi_dma_buf[0];

            if      (cmd == 0xC1) { flag_read_m1   = 1; }
            else if (cmd == 0xC2) { flag_read_m2   = 1; }
            else if (cmd == 0xC3) { flag_read_m3   = 1; }
            else if (cmd == 0xD2) { flag_throttle  = 1; }
            else if (cmd == 0xD1) { flag_throttle  = 0; }
            else if (cmd == 0xD3) { flag_pulse_run = 1; }
            else if (cmd == 0xF1) {
                if(motors[0].run_state == RUN_IDLE && motors[0].current_speed == 0)
                    motors[0].direction = 1;
            }
            else if (cmd == 0xF2) {
                if(motors[0].run_state == RUN_IDLE && motors[0].current_speed == 0)
                    motors[0].direction = 2;
            }
            else if (cmd == 0xF3) {
                if(motors[1].run_state == RUN_IDLE && motors[1].current_speed == 0)
                    motors[1].direction = 1;
            }
            else if (cmd == 0xF4) {
                if(motors[1].run_state == RUN_IDLE && motors[1].current_speed == 0)
                    motors[1].direction = 2;
            }
            else if (cmd == 0xF5) {
                if(motors[2].run_state == RUN_IDLE && motors[2].current_speed == 0)
                    motors[2].direction = 1;
            }
            else if (cmd == 0xF6) {
                if(motors[2].run_state == RUN_IDLE && motors[2].current_speed == 0)
                    motors[2].direction = 2;
            }
        }
    }
}

// ==========================================
// 4. UART 错误恢复
// ==========================================
void HAL_UART_ErrorCallback(UART_HandleTypeDef *huart)
{
    if (huart->Instance == UART4)
    {
        HAL_UARTEx_ReceiveToIdle_DMA(&huart4, hmi_dma_buf, HMI_RX_BUF_SIZE);
        __HAL_DMA_DISABLE_IT(huart4.hdmarx, DMA_IT_HT);
    }
}

// ==========================================
// 5. 切换画面
// ==========================================
void HMI_Switch_Screen(uint16_t screen_id)
{
    uint8_t cmd[9];
    cmd[0] = 0xEE; cmd[1] = 0xB1; cmd[2] = 0x00;
    cmd[3] = (screen_id >> 8) & 0xFF;
    cmd[4] = screen_id & 0xFF;
    cmd[5] = 0xFF; cmd[6] = 0xFC; cmd[7] = 0xFF; cmd[8] = 0xFF;
    HMI_Send_Cmd(cmd, 9);
}

// ==========================================
// 6. 更新文本控件
// ==========================================
void HMI_Update_Text(uint16_t screen_id, uint16_t control_id, char *str)
{
    uint8_t cmd[64];
    uint16_t idx = 0;
    uint16_t str_len = strlen(str);

    cmd[idx++] = 0xEE; cmd[idx++] = 0xB1;
    cmd[idx++] = 0x10;  // CMD
    cmd[idx++] = 0x00;  // Picture_ID 高字节固定 0
    cmd[idx++] = screen_id & 0xFF;
    cmd[idx++] = 0x00;  // Control_ID 高字节固定 0
    cmd[idx++] = control_id & 0xFF;

    for(uint16_t i = 0; i < str_len; i++)
        cmd[idx++] = (uint8_t)str[i];

    cmd[idx++] = 0xFF; cmd[idx++] = 0xFC;
    cmd[idx++] = 0xFF; cmd[idx++] = 0xFF;

    HMI_Send_Cmd(cmd, idx);
}

// ==========================================
// 7. 业务层：发送速度/脉冲数字
// ==========================================
void HMI_Update_Speed(uint16_t screen_id, uint16_t control_id, int32_t val)
{
    char str_buf[16];
    snprintf(str_buf, sizeof(str_buf), "%d", val);
    HMI_Update_Text(screen_id, control_id, str_buf);
}

void HMI_Update_Pulse(uint16_t screen_id, uint16_t control_id, uint32_t val)
{
    char str_buf[20];
    snprintf(str_buf, sizeof(str_buf), "%lu", (unsigned long)val);
    HMI_Update_Text(screen_id, control_id, str_buf);
}

// ==========================================
// 8. 发送读取控件指令
// ==========================================
static void HMI_Send_Query(uint16_t screen_id, uint16_t control_id)
{
    // 清空接收标志，准备接收屏幕回复
    hmi_rx_flag = 0;

    uint8_t cmd[11];
    cmd[0] = 0xEE; cmd[1] = 0xB1; cmd[2] = 0x11;
    cmd[3] = (screen_id >> 8) & 0xFF;
    cmd[4] = screen_id & 0xFF;
    cmd[5] = (control_id >> 8) & 0xFF;
    cmd[6] = control_id & 0xFF;
    cmd[7] = 0xFF; cmd[8] = 0xFC; cmd[9] = 0xFF; cmd[10] = 0xFF;

    HMI_Send_Cmd(cmd, 11);
}

// ==========================================
// 9. 解析屏幕回复的参数数据
//    回复帧: EE B1 11 ScrH ScrL CtlH CtlL ?? [ASCII...] FF FC FF FF
//    返回 atoi 结果，失败返回 -1
// ==========================================
static int HMI_Parse_Response(uint16_t control_id)
{
    if (hmi_rx_len < 9) return -1;

    for (int i = 0; i <= (int)hmi_rx_len - 9; i++)
    {
        if (hmi_rx_buf[i] == 0xEE && hmi_rx_buf[i+1] == 0xB1)
        {
            if (hmi_rx_buf[i+6] == (control_id & 0xFF))
            {
                return atoi((char*)&hmi_rx_buf[i+8]);
            }
        }
    }
    return -1;
}

// ==========================================
// 10. 参数读取器：启动（表驱动状态机）
//
// 工作原理：
//   1. 将参数表（screen_id, control_id, 目标变量指针）填入运行时表
//   2. 状态机从 step 0 开始，每个 step 分两阶段：
//      phase 0 (TX): 向屏幕发送查询指令
//      phase 1 (RX): 等待屏幕回复，解析数据写入目标变量
//   3. 超时 200ms 自动跳过当前 step
//   4. 全部 step 完成后校验参数、切回主页
// ==========================================
static void ParamReader_Start(const ParamReadItem_t *tmpl, MotorConfig_t *cfg)
{
    // 构建运行时表：把目标变量指针填入
    // 顺序：set_pulses, max_speed, start_speed, accel
    for (int i = 0; i < 4; i++)
    {
        runtime_table[i].screen_id  = tmpl[i].screen_id;
        runtime_table[i].control_id = tmpl[i].control_id;
        runtime_table[i].is_uint32  = tmpl[i].is_uint32;
    }
    runtime_table[0].target_var = &cfg->set_pulses;
    runtime_table[1].target_var = &cfg->max_speed;
    runtime_table[2].target_var = &cfg->start_speed;
    runtime_table[3].target_var = &cfg->accel;

    current_cfg = cfg;

    param_reader.table        = runtime_table;
    param_reader.total_steps  = 4;
    param_reader.current_step = 0;
    param_reader.phase        = 0;  // 从 TX 开始
    param_reader.active       = 1;

    UART_printf(&huart1, "[HMI] ParamReader Start (Screen %d)\r\n",
                tmpl[0].screen_id);
}

// ==========================================
// 11. 参数读取器：驱动（每次调用推进一步）
// ==========================================
static void ParamReader_Run(void)
{
    if (!param_reader.active) return;

    const ParamReadItem_t *item = &param_reader.table[param_reader.current_step];

    // --- TX 阶段：发送查询指令 ---
    if (param_reader.phase == 0)
    {
        HMI_Send_Query(item->screen_id, item->control_id);
        param_reader.wait_timer = HW_GetTick();
        param_reader.phase = 1;
        return;
    }

    // --- RX 阶段：用帧解析器扫描环形缓冲区 ---
    {
        uint32_t frame_len = UART0_FrameParse();
        if (frame_len > 0)
        {
            // 调试：打印rec_buf前16字节
            UART_printf(&huart1, "[HMI] Frame len=%d: ", frame_len);
            for (uint32_t d = 0; d < frame_len && d < 16; d++)
                UART_printf(&huart1, "%02X ", uart0_rec_buf[d]);
            UART_printf(&huart1, "\r\n");

            // 帧解析器不保留0xEE头，rec_buf从0xB1开始
            // 实际格式: B1 11 ScrH ScrL CtlH CtlL ?? [ASCII...] FF FC FF FF
            int val = -1;
            if (frame_len >= 8 && uart0_rec_buf[0] == 0xB1 && uart0_rec_buf[1] == 0x11)
            {
                uint16_t frame_scr = (uart0_rec_buf[2] << 8) | uart0_rec_buf[3];
                if (frame_scr == item->screen_id && uart0_rec_buf[5] == (item->control_id & 0xFF))
                {
                    val = atoi((char*)&uart0_rec_buf[7]);
                }
            }

            if (val != -1)
            {
                if (item->is_uint32)
                    *(uint32_t*)item->target_var = (uint32_t)val;
                else
                    *(int32_t*)item->target_var = (int32_t)val;

                UART_printf(&huart1, "[HMI] Read OK: Scr%d Ctrl%d = %d\r\n",
                            item->screen_id, item->control_id, val);
                goto next_step;
            }
            else
            {
                UART_printf(&huart1, "[HMI] Skip non-data frame\r\n");
                return;
            }
        }
    }

    // --- 超时检查（200ms，留足够时间等第二帧） ---
    if (HW_GetTick() - param_reader.wait_timer > 200)
    {
        UART_printf(&huart1, "[HMI] Timeout: Scr%d Ctrl%d\r\n",
                    item->screen_id, item->control_id);
        goto next_step;
    }
    return;  // 继续等待

next_step:
    param_reader.current_step++;
    param_reader.phase = 0;

    // 全部读完
    if (param_reader.current_step >= param_reader.total_steps)
    {
        Param_Validate(current_cfg);
        HMI_Switch_Screen(0);  // 切回主页
        param_reader.active = 0;

        UART_printf(&huart1, "[HMI] ReadDone: Spd=%d Start=%d Acc=%d Pulse=%lu\r\n",
                    current_cfg->max_speed,
                    current_cfg->start_speed,
                    current_cfg->accel,
                    (unsigned long)current_cfg->set_pulses);
    }
}

// ==========================================
// 12. 参数校验
// ==========================================
static void Param_Validate(MotorConfig_t *cfg)
{
    if (cfg->max_speed > 100000)  cfg->max_speed = 100000;
    if (cfg->max_speed < 10)      cfg->max_speed = 10;
    if (cfg->start_speed < 0)     cfg->start_speed = 0;
    if (cfg->accel < 1)           cfg->accel = 1;
    if (cfg->set_pulses == 0)     cfg->set_pulses = 1;
}

// ==========================================
// 13.【核心】HMI 状态机管理器
//     由 task1_hmi 每 10ms 调用
//
// 优先级调度：
//   1. 正在读取参数 → 驱动状态机（不刷新主页）
//   2. 新的参数保存请求 → 启动对应电机的参数读取
//   3. 油门/脉冲状态变化 → 打印调试信息
// ==========================================
void Task_HMI_Manager(void)
{
    // === 优先级 1：正在读取参数，驱动状态机 ===
    if (param_reader.active)
    {
        ParamReader_Run();
        return;  // 读取期间不刷新主页
    }

    // === 优先级 2：检查新的参数读取请求 ===
    if (flag_read_m1)
    {
        flag_read_m1 = 0;
        UART_printf(&huart1, "[HMI RX] C1 -> M1 Config Confirm\r\n");
        ParamReader_Start(M1_ParamTable, &M1_Config);
        return;
    }
    if (flag_read_m2)
    {
        flag_read_m2 = 0;
        UART_printf(&huart1, "[HMI RX] C2 -> M2 Config Confirm\r\n");
        ParamReader_Start(M2_ParamTable, &M2_Config);
        return;
    }
    if (flag_read_m3)
    {
        flag_read_m3 = 0;
        UART_printf(&huart1, "[HMI RX] C3 -> M3 Config Confirm\r\n");
        ParamReader_Start(M3_ParamTable, &M3_Config);
        return;
    }

    // === 优先级 3：打印油门/脉冲指令状态变化 ===
    static uint8_t last_throttle = 0;
    static uint8_t last_pulse_run = 0;
    if (flag_throttle != last_throttle)
    {
        last_throttle = flag_throttle;
        if (flag_throttle)
            UART_printf(&huart1, "[HMI RX] D2 -> Throttle ON\r\n");
        else
            UART_printf(&huart1, "[HMI RX] D1 -> Throttle OFF\r\n");
    }
    if (flag_pulse_run != last_pulse_run)
    {
        last_pulse_run = flag_pulse_run;
        if (flag_pulse_run)
            UART_printf(&huart1, "[HMI RX] D3 -> Pulse Run\r\n");
    }
}