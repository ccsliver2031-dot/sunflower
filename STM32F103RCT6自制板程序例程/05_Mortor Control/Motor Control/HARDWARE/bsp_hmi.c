#include "bsp_hmi.h"
#include "usart.h"
#include <string.h>
#include <stdio.h>
#include <stdarg.h>
#include <stdlib.h>
#include "bsp_uart.h"
#include "bsp_motor.h"

// ==========================================
// 接收缓冲区
// ==========================================
uint8_t  hmi_rx_buf[HMI_RX_BUF_SIZE];
uint16_t hmi_rx_len = 0;
volatile uint8_t hmi_rx_flag = 0;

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
    // 强制锁死 485 芯片方向，实现全双工
    HAL_GPIO_WritePin(GPIOB, GPIO_PIN_5, GPIO_PIN_SET);   // PB5: UART5 永远发送
    HAL_GPIO_WritePin(GPIOB, GPIO_PIN_6, GPIO_PIN_RESET); // PB6: UART4 永远接收

    // 开启 UART4 的 DMA 空闲中断接收
    HAL_UARTEx_ReceiveToIdle_DMA(&huart4, hmi_rx_buf, HMI_RX_BUF_SIZE);
    __HAL_DMA_DISABLE_IT(huart4.hdmarx, DMA_IT_HT);
}

// ==========================================
// 2. 底层发送（带调试抄送）
// ==========================================
void HMI_Send_Cmd(uint8_t *cmd, uint16_t len)
{
    HAL_UART_Transmit(&huart5, cmd, len, 50);
}

// ==========================================
// 3.【核心】DMA 空闲中断回调
// ==========================================
void HAL_UARTEx_RxEventCallback(UART_HandleTypeDef *huart, uint16_t Size)
{
    if (huart->Instance == UART4)
    {
        // 立刻重新开启接收，最小化盲区
        HAL_UARTEx_ReceiveToIdle_DMA(&huart4, hmi_rx_buf, HMI_RX_BUF_SIZE);
        __HAL_DMA_DISABLE_IT(huart4.hdmarx, DMA_IT_HT);

        hmi_rx_len = Size;

        // --- 临时调试代码：把收到的所有原始字节全部原封不动打印出来 ---
        UART_printf(&huart1, "[RAW RX] Len=%d Data: ", Size);
        for (uint16_t k = 0; k < Size; k++) {
            UART_printf(&huart1, "%02X ", hmi_rx_buf[k]);
        }
        UART_printf(&huart1, "\r\n");

        // --- 无条件扫描：不管数据怎么排列，都逐字节搜索控制指令 ---
        for (uint16_t i = 0; i < Size; i++)
        {
            uint8_t cmd = hmi_rx_buf[i];

            // --- 跳过 EE B1 长包内的数据，但同时标记 hmi_rx_flag ---
            if (cmd == 0xEE && (i + 1) < Size && hmi_rx_buf[i + 1] == 0xB1)
            {
                hmi_rx_flag = 1;
                // 快速跳过这个 EE B1 包：找到尾部 FF FC FF FF
                for (uint16_t j = i + 2; j + 3 < Size; j++)
                {
                    if (hmi_rx_buf[j] == 0xFF && hmi_rx_buf[j+1] == 0xFC
                        && hmi_rx_buf[j+2] == 0xFF && hmi_rx_buf[j+3] == 0xFF)
                    {
                        i = j + 3;  // 跳到包尾，外层 for 的 i++ 会再+1
                        break;
                    }
                }
                continue;
            }

            // --- 单字节控制指令 ---
            if      (cmd == 0xC1) { flag_read_m1   = 1; }  // M1 配置确认
            else if (cmd == 0xC2) { flag_read_m2   = 1; }  // M2 配置确认
            else if (cmd == 0xC3) { flag_read_m3   = 1; }  // M3 配置确认
            else if (cmd == 0xD2) { flag_throttle  = 1; }  // 油门按下
            else if (cmd == 0xD1) { flag_throttle  = 0; }  // 油门松开
            else if (cmd == 0xD3) { flag_pulse_run = 1; }  // 指定脉冲运行
            
            // --- 方向控制 ---
            else if (cmd == 0xF1) { Motor_SetDir(0, 1); }  // M1 前进
            else if (cmd == 0xF2) { Motor_SetDir(0, 0); }  // M1 后退
            else if (cmd == 0xF3) { Motor_SetDir(1, 1); }  // M2 前进
            else if (cmd == 0xF4) { Motor_SetDir(1, 0); }  // M2 后退
            else if (cmd == 0xF5) { Motor_SetDir(2, 1); }  // M3 前进
            else if (cmd == 0xF6) { Motor_SetDir(2, 0); }  // M3 后退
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
        HAL_UARTEx_ReceiveToIdle_DMA(&huart4, hmi_rx_buf, HMI_RX_BUF_SIZE);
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

    cmd[idx++] = 0xEE; cmd[idx++] = 0xB1; cmd[idx++] = 0x10;
    cmd[idx++] = (screen_id >> 8) & 0xFF;
    cmd[idx++] = screen_id & 0xFF;
    cmd[idx++] = (control_id >> 8) & 0xFF;
    cmd[idx++] = control_id & 0xFF;
    cmd[idx++] = 0x11;  // 文本控件属性字节

    for(uint16_t i = 0; i < str_len; i++)
        cmd[idx++] = (uint8_t)str[i];

    cmd[idx++] = 0xFF; cmd[idx++] = 0xFC;
    cmd[idx++] = 0xFF; cmd[idx++] = 0xFF;

    HAL_UART_Transmit(&huart5, cmd, idx, 50);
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
// 10. 参数读取器：启动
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
        param_reader.wait_timer = HAL_GetTick();
        param_reader.phase = 1;
        return;
    }

    // --- RX 阶段：等待屏幕回复 ---
    if (hmi_rx_flag)
    {
        hmi_rx_flag = 0;
        int val = HMI_Parse_Response(item->control_id);

        if (val != -1)
        {
            // 解析成功：写入目标变量，跳到下一步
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
            // 解析失败：收到的是无关帧（事件帧等），不跳步，继续等真正的数据帧
            UART_printf(&huart1, "[HMI] Skip non-data frame (Len:%d): ", hmi_rx_len);
            for (uint16_t i = 0; i < hmi_rx_len; i++)
                UART_printf(&huart1, "%02X ", hmi_rx_buf[i]);
            UART_printf(&huart1, "\r\n");
            return;  // ← 关键：不跳步，继续等待，直到超时
        }
    }

    // --- 超时检查（200ms，留足够时间等第二帧） ---
    if (HAL_GetTick() - param_reader.wait_timer > 200)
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

    // === 优先级 4：静默丢弃未处理的长包 ===
    if (hmi_rx_flag)
    {
        hmi_rx_flag = 0;
        // 增加这段“照妖镜”打印代码
        UART_printf(&huart1, "[HMI] Unknown Packet (Len=%d): ", hmi_rx_len);
        for(int i = 0; i < hmi_rx_len; i++) {
            UART_printf(&huart1, "%02X ", hmi_rx_buf[i]);
        }
        UART_printf(&huart1, "\r\n");
    }
}