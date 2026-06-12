/**
 * @file    bsp_motor.c
 * @brief   三轴步进电机驱动模块
 *
 * 核心功能：
 *   - 梯形加减速曲线（加速→匀速→减速）状态机
 *   - 两种工作模式：油门模式（MODE_THROTTLE）和脉冲模式（MODE_PULSE）
 *   - 脉冲模式支持动态刹车点检测（抛物线减速精准停车）
 *   - 硬件 PWM 输出 + 独立定时器脉冲计数
 *
 * 硬件绑定（由 Motor_Init 配置）：
 *   M1: TIM3_CH1(PWM) + TIM4(计数) + PA6(方向)
 *   M2: TIM8_CH1(PWM) + TIM5(计数) + PA7(方向)
 *   M3: TIM1_CH1(PWM) + TIM2(计数) + PA8(方向)
 *
 * 调用关系：task0(1ms) → Motor_Task() → Motor_RunOne() × 3
 */
#include "bsp_motor.h"
#include "bsp_hw.h"
#include "bsp_uart.h"
#include "tim.h"
#include "usart.h"

Motor_t motors[MOTOR_COUNT];

// ==========================================
// 内部函数声明
// ==========================================
static void Motor_SetFreq(Motor_t *m, int32_t freq_hz);
static void Motor_UpdatePulses(Motor_t *m);
static void Motor_RunOne(Motor_t *m);

// ==========================================
// 1. 初始化
// ==========================================
void Motor_Init(void)
{
    // --- M1: TIM3 CH1 → TIM4 计数 ---
    motors[0].htim_pwm     = &htim3;
    motors[0].pwm_channel  = TIM_CHANNEL_1;
    motors[0].htim_counter = &htim4;
    motors[0].dir_port     = M1_DIR_GPIO_Port;
    motors[0].dir_pin      = M1_DIR_Pin;
    motors[0].config       = &M1_Config;

    // --- M2: TIM8 CH1 → TIM5 计数 ---
    motors[1].htim_pwm     = &htim8;
    motors[1].pwm_channel  = TIM_CHANNEL_1;
    motors[1].htim_counter = &htim5;
    motors[1].dir_port     = M2_DIR_GPIO_Port;
    motors[1].dir_pin      = M2_DIR_Pin;
    motors[1].config       = &M2_Config;

    // --- M3: TIM1 CH1 → TIM2 计数 ---
    motors[2].htim_pwm     = &htim1;
    motors[2].pwm_channel  = TIM_CHANNEL_1;
    motors[2].htim_counter = &htim2;
    motors[2].dir_port     = M3_DIR_GPIO_Port;
    motors[2].dir_pin      = M3_DIR_Pin;
    motors[2].config       = &M3_Config;

    // --- 初始化运行时状态 ---
    for (int i = 0; i < MOTOR_COUNT; i++)
    {
        motors[i].run_state     = RUN_IDLE;
        motors[i].mode          = MODE_NONE;
        motors[i].direction     = 0;  // 空挡
        motors[i].current_speed = 0;
        motors[i].pulse_count   = 0;
        motors[i].last_cnt      = 0;
        motors[i].decel_initial_rem   = 0;
        motors[i].decel_initial_speed = 0;
        motors[i].decel    = 0;
        motors[i].stopping = 0;

        // 方向引脚初始为低电平（空挡/停止）
        HW_GPIO_Write(motors[i].dir_port, motors[i].dir_pin, HW_GPIO_LOW);
    }

    // --- 启用 Auto-Reload Preload (ARPE) ---
    // 关键！使新 ARR 在下一个自然溢出时才生效
    // 避免 GenerateEvent 强制复位计数器导致的脉冲畸变
    HW_TIM_EnableARPE(&htim1);
    HW_TIM_EnableARPE(&htim3);
    HW_TIM_EnableARPE(&htim8);

    // 启用 OC Preload（CCR 也在溢出时更新）
    HW_TIM_EnableOCPreload(&htim1);
    HW_TIM_EnableOCPreload(&htim3);
    HW_TIM_EnableOCPreload(&htim8);

    // --- 启动 PWM（初始 CCR=0，不输出） ---
    HW_PWM_Start(&htim1, TIM_CHANNEL_1);
    HW_TIM_EnableMOE(&htim1);
    HW_PWM_SetCompare(&htim1, TIM_CHANNEL_1, 0);

    HW_PWM_Start(&htim3, TIM_CHANNEL_1);
    HW_PWM_SetCompare(&htim3, TIM_CHANNEL_1, 0);

    HW_PWM_Start(&htim8, TIM_CHANNEL_1);
    HW_TIM_EnableMOE(&htim8);
    HW_PWM_SetCompare(&htim8, TIM_CHANNEL_1, 0);

    // --- 启动从模式脉冲计数器 ---
    HW_Counter_Start(&htim2);
    HW_Counter_Start(&htim4);
    HW_Counter_Start(&htim5);

    UART_printf(&huart1, "[Motor] Init OK\r\n");
}

// ==========================================
// 2. 设置 PWM 频率
//    PSC=71 → 1MHz 时钟
//    ARPE 已启用：ARR/CCR 在下一次溢出时自动加载
// ==========================================
static void Motor_SetFreq(Motor_t *m, int32_t freq_hz)
{
    if (freq_hz <= 0)
    {
        // 临时关闭 OC Preload，让 CCR=0 立刻生效，不多跑一步
        HW_TIM_DisableOCPreload(m->htim_pwm);
        HW_PWM_SetCompare(m->htim_pwm, m->pwm_channel, 0);
        HW_TIM_EnableOCPreload(m->htim_pwm);
        return;
    }
    if (freq_hz > 100000) freq_hz = 100000;
    if (freq_hz < 15)     freq_hz = 15;

    uint32_t old_ccr = HW_PWM_GetCompare(m->htim_pwm, m->pwm_channel);
    uint32_t arr = (1000000 / freq_hz) - 1;

    HW_PWM_SetARR(m->htim_pwm, arr);
    HW_PWM_SetCompare(m->htim_pwm, m->pwm_channel, arr / 2);

    // 仅从停止→启动时，强制加载一次（避免等待旧 ARR 溢出的长延迟）
    if (old_ccr == 0)
    {
        HW_TIM_GenerateUpdate(m->htim_pwm);
        // GenerateEvent 会通过 TRGO 让从计数器多数 1 个脉冲
        // 重新读取计数器消除这个误差
        m->last_cnt = HW_Counter_Read(m->htim_counter);
    }
}

// ==========================================
// 3. 从硬件计数器更新脉冲数
// ==========================================
static void Motor_UpdatePulses(Motor_t *m)
{
    uint16_t cnt   = HW_Counter_Read(m->htim_counter);
    uint16_t delta = cnt - m->last_cnt;
    m->last_cnt    = cnt;
    m->pulse_count += delta;
}

// ==========================================
// 快速整数开方算法（纯位运算，无乘除，极快）
// 用于精确计算抛物线减速速度
// 原理：二分法逐位确定结果的每一位，从最高位开始
// 输入：64位整数，输出：32位整数平方根（向下取整）
// 时间复杂度：O(1)，固定32次循环
// ==========================================
static uint32_t int_sqrt64(uint64_t val) {
    uint64_t res = 0;
    uint64_t bit = 1ULL << 62;
    while (bit > val) bit >>= 2;
    while (bit != 0) {
        if (val >= res + bit) {
            val -= res + bit;
            res = (res >> 1) + bit;
        } else {
            res >>= 1;
        }
        bit >>= 2;
    }
    return (uint32_t)res;
}

// ==========================================
// 4.【核心】单电机动态曲线 switch-case 状态机
//
// 状态流转：
//   RUN_IDLE(0) ──启动──→ RUN_ACCEL(1) ──到速──→ RUN_CONST(2)
//       ↑                    │                      │
//       │                    └──刹车点检测───────────┘
//       │                           ↓
//       └────────── RUN_DECEL(3) ←──┘
//
// 油门模式：flag_throttle=1 加速，=0 减速到零
// 脉冲模式：脉冲计数达到 set_pulses 时精准停车
//   减速曲线：V = V_init * sqrt(rem / rem_init)  （抛物线）
// ==========================================
static void Motor_RunOne(Motor_t *m)
{
    MotorConfig_t *cfg = m->config;

    // 脉冲模式才更新计数
    if (m->mode == MODE_PULSE && m->run_state != RUN_IDLE)
        Motor_UpdatePulses(m);

    switch (m->run_state)
    {
        // ==========================================
        // case 0: 待机
        // ==========================================
        case RUN_IDLE:
            break;

        // ==========================================
        // case 1: 加速段
        // ==========================================
        case RUN_ACCEL:
            // --- 油门模式：检查松手 ---
            if (m->mode == MODE_THROTTLE && !flag_throttle)
            {
                m->run_state = RUN_DECEL;
                break;
            }

            // --- 线性加速 ---
            if (m->current_speed < cfg->max_speed)
            {
                m->current_speed += cfg->accel;
                if (m->current_speed > cfg->max_speed)
                    m->current_speed = cfg->max_speed;
            }

            // --- 脉冲模式：动态刹车点检测 ---
            if (m->mode == MODE_PULSE)
            {
                uint32_t rem = 0;
                if (cfg->set_pulses > m->pulse_count)
                    rem = cfg->set_pulses - m->pulse_count;
                
                // 实时计算刹车所需距离 S = V^2 / 2a
                // a = accel * 1000 (Hz/s), 2a = accel * 2000
                uint64_t v2 = (uint64_t)m->current_speed * m->current_speed;
                uint32_t req_dist = v2 / (2000 * cfg->accel);
                
                // 剩余距离 <= 理论刹车距离 + 50(缓冲)，立即切入减速
                // 这个判定天然兼容三角形运动，脉冲刚到一半就会自动触发
                if (rem <= req_dist + 50)
                {
                    m->run_state = RUN_DECEL;
                    m->decel_initial_rem = (rem == 0) ? 1 : rem;
                    m->decel_initial_speed = m->current_speed;
                    break;
                }
            }

            // --- 到达 max_speed → 进入匀速 ---
            if (m->current_speed >= cfg->max_speed)
            {
                m->run_state = RUN_CONST;
            }
            break;

        // ==========================================
        // case 2: 匀速段
        // ==========================================
        case RUN_CONST:
            m->current_speed = cfg->max_speed;

            if (m->mode == MODE_THROTTLE)
            {
                if (!flag_throttle)
                    m->run_state = RUN_DECEL;
            }
            else // MODE_PULSE
            {
                uint32_t rem = 0;
                if (cfg->set_pulses > m->pulse_count)
                    rem = cfg->set_pulses - m->pulse_count;
                
                uint64_t v2 = (uint64_t)m->current_speed * m->current_speed;
                uint32_t req_dist = v2 / (2000 * cfg->accel);
                
                if (rem <= req_dist + 50)
                {
                    m->run_state = RUN_DECEL;
                    m->decel_initial_rem = (rem == 0) ? 1 : rem;
                    m->decel_initial_speed = m->current_speed;
                }
            }
            break;

        // ==========================================
        // case 3: 减速段
        // ==========================================
        case RUN_DECEL:
            // --- Motor_Stop: 线性减速到零 ---
            if (m->stopping)
            {
                if (m->current_speed > 0)
                {
                    m->current_speed -= m->decel;
                    if (m->current_speed <= 0)
                    {
                        m->current_speed = 0;
                        m->run_state = RUN_IDLE;
                        m->mode = MODE_NONE;
                        m->stopping = 0;
                    }
                }
                break;
            }

            // --- 油门模式：线性减速 ---
            if (m->mode == MODE_THROTTLE)
            {
                if (flag_throttle)
                {
                    m->run_state = RUN_ACCEL;
                    break;
                }

                if (m->current_speed > cfg->start_speed)
                {
                    m->current_speed -= cfg->accel;
                    if (m->current_speed < cfg->start_speed)
                        m->current_speed = cfg->start_speed;
                }

                if (m->current_speed <= cfg->start_speed)
                {
                    m->current_speed = 0;
                    m->run_state = RUN_IDLE;
                    m->mode = MODE_NONE;
                }
            }
            // --- 脉冲模式：动态闭环精准减速 ---
            else
            {
                uint32_t rem = 0;
                if (cfg->set_pulses > m->pulse_count)
                    rem = cfg->set_pulses - m->pulse_count;
                
                if (rem > 0)
                {
                    // V_req = V_init * sqrt(rem / rem_init)
                    uint64_t v_init_sq = (uint64_t)m->decel_initial_speed * m->decel_initial_speed;
                    uint64_t req_v2 = v_init_sq * rem / m->decel_initial_rem;
                    uint32_t req_v = int_sqrt64(req_v2);
                    
                    // 限制速度下限，防止卡死
                    if (req_v < cfg->start_speed) req_v = cfg->start_speed;
                    
                    // 保证速度只降不升，平滑过渡
                    if (req_v < m->current_speed) m->current_speed = req_v;
                }
                else
                {
                    // 剩余脉冲耗尽，精准停车
                    m->current_speed = 0;
                    m->run_state = RUN_IDLE;
                    m->mode = MODE_NONE;
                }
            }
            break;
    }

    // 输出方向引脚
    if(m->current_speed > 0 && m->direction != 0) {
        if(m->direction == 1)
            HW_GPIO_Write(m->dir_port, m->dir_pin, HW_GPIO_HIGH);    // 正转=高
        else if(m->direction == 2)
            HW_GPIO_Write(m->dir_port, m->dir_pin, HW_GPIO_LOW);     // 反转=低
    } else {
        // 停止或空挡时，方向引脚保持低电平
        HW_GPIO_Write(m->dir_port, m->dir_pin, HW_GPIO_LOW);
    }

    // 输出到硬件
    Motor_SetFreq(m, m->current_speed);
}

// ==========================================
// 5. 电机总任务（每 1ms 由 task0 调用）
//
// 三大入口：
//   1. 脉冲模式启动：flag_pulse_run 置位时，启动已设方向的电机
//   2. 油门模式启动：flag_throttle=1 时，空闲电机自动进入油门模式
//   3. 驱动所有电机：遍历调用 Motor_RunOne() 执行状态机
// ==========================================
void Motor_Task(void)
{
    // --- 脉冲模式启动 ---
    if (flag_pulse_run)
    {
        flag_pulse_run = 0;

        uint8_t all_idle = 1;
        uint8_t any_have_dir = 0;
        for (int i = 0; i < MOTOR_COUNT; i++) {
            if (motors[i].run_state != RUN_IDLE) all_idle = 0;
            if (motors[i].direction != 0) any_have_dir = 1;
        }

        if (all_idle && any_have_dir)
        {
            uint8_t started = 0;
            for (int i = 0; i < MOTOR_COUNT; i++)
            {
                // 只启动已设方向的电机，没设方向的跳过
                if (motors[i].direction == 0) continue;

                motors[i].mode          = MODE_PULSE;
                motors[i].run_state     = RUN_ACCEL;
                motors[i].current_speed = motors[i].config->start_speed;
                motors[i].pulse_count   = 0;
                motors[i].last_cnt      = HW_Counter_Read(motors[i].htim_counter);
                motors[i].decel_initial_rem   = 0;
                motors[i].decel_initial_speed = 0;
                started++;
            }
            UART_printf(&huart1, "[Motor] Pulse Start (%d motors)\r\n", started);
        }
        else if (!any_have_dir)
        {
            UART_printf(&huart1, "[Motor] Error: No direction set!\r\n");
        }
    }

    // --- 油门模式启动（仅从 IDLE 进入） ---
    if (flag_throttle)
    {
        for (int i = 0; i < MOTOR_COUNT; i++)
        {
            if (motors[i].run_state == RUN_IDLE && motors[i].direction != 0)
            {
                motors[i].mode          = MODE_THROTTLE;
                motors[i].run_state     = RUN_ACCEL;
                motors[i].current_speed = motors[i].config->start_speed;
            }
        }
    }

    // --- 驱动每个电机 ---
    for (int i = 0; i < MOTOR_COUNT; i++)
        Motor_RunOne(&motors[i]);
}

// ==========================================
// 6. 查询接口
// ==========================================
int32_t Motor_GetSpeed(uint8_t id)
{
    if (id >= MOTOR_COUNT) return 0;
    return motors[id].current_speed;
}

uint32_t Motor_GetPulses(uint8_t id)
{
    if (id >= MOTOR_COUNT) return 0;
    return motors[id].pulse_count;
}

// ==========================================
// 方案接口函数（供老师方案调用，不改动原有逻辑）
//
// Motor_Set()    - 一次设定所有参数并立即启动电机
// Motor_Stop()   - 以设定减速度减速到零
// Motor_SetSpeed() - 直接设定当前速度（油门模式用）
// Motor_Dive()   - 单电机驱动（定时器周期调用）
// ==========================================

// 电机控制函数：一次设定所有参数并启动
void Motor_Set(uint8_t id, uint8_t dir, uint32_t pulses,
               int32_t start_spd, int32_t accel, int32_t decel, int32_t max_spd)
{
    if (id >= MOTOR_COUNT) return;
    Motor_t *m = &motors[id];
    if (m->run_state != RUN_IDLE) return;  // 必须空闲

    m->direction = dir;
    m->config->set_pulses  = pulses;
    m->config->start_speed = start_spd;
    m->config->accel       = accel;
    m->config->max_speed   = max_spd;
    m->decel               = decel;

    m->mode          = MODE_PULSE;
    m->current_speed = start_spd;
    m->run_state     = RUN_ACCEL;
    m->pulse_count   = 0;
    m->last_cnt      = HW_Counter_Read(m->htim_counter);
    m->decel_initial_rem   = 0;
    m->decel_initial_speed = 0;
    m->stopping      = 0;
}

// 电机停止函数：以设定减速度减速到零
void Motor_Stop(uint8_t id)
{
    if (id >= MOTOR_COUNT) return;
    Motor_t *m = &motors[id];
    if (m->run_state == RUN_IDLE) return;

    m->stopping = 1;
    m->run_state = RUN_DECEL;
}

// 速度设定函数：直接设定当前速度（油门模式用）
void Motor_SetSpeed(uint8_t id, int32_t spd)
{
    if (id >= MOTOR_COUNT) return;
    motors[id].current_speed = spd;
}

// 电机驱动函数：定时器周期调用（单电机）
void Motor_Dive(uint8_t id)
{
    if (id >= MOTOR_COUNT) return;
    Motor_RunOne(&motors[id]);
}
