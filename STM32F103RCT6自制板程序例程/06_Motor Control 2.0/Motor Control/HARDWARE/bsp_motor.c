#include "bsp_motor.h"
#include "tim.h"
#include "bsp_uart.h"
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

        // 方向引脚初始为低电平（空挡/停止）
        HAL_GPIO_WritePin(motors[i].dir_port, motors[i].dir_pin, GPIO_PIN_RESET);
    }

    // --- 启用 Auto-Reload Preload (ARPE) ---
    // 关键！使新 ARR 在下一个自然溢出时才生效
    // 避免 GenerateEvent 强制复位计数器导致的脉冲畸变
    htim1.Instance->CR1 |= TIM_CR1_ARPE;
    htim3.Instance->CR1 |= TIM_CR1_ARPE;
    htim8.Instance->CR1 |= TIM_CR1_ARPE;

    // 启用 OC Preload（CCR 也在溢出时更新）
    htim1.Instance->CCMR1 |= TIM_CCMR1_OC1PE;
    htim3.Instance->CCMR1 |= TIM_CCMR1_OC1PE;
    htim8.Instance->CCMR1 |= TIM_CCMR1_OC1PE;

    // --- 启动 PWM（初始 CCR=0，不输出） ---
    HAL_TIM_PWM_Start(&htim1, TIM_CHANNEL_1);
    __HAL_TIM_MOE_ENABLE(&htim1);
    __HAL_TIM_SET_COMPARE(&htim1, TIM_CHANNEL_1, 0);

    HAL_TIM_PWM_Start(&htim3, TIM_CHANNEL_1);
    __HAL_TIM_SET_COMPARE(&htim3, TIM_CHANNEL_1, 0);

    HAL_TIM_PWM_Start(&htim8, TIM_CHANNEL_1);
    __HAL_TIM_MOE_ENABLE(&htim8);
    __HAL_TIM_SET_COMPARE(&htim8, TIM_CHANNEL_1, 0);

    // --- 启动从模式脉冲计数器 ---
    HAL_TIM_Base_Start(&htim2);
    HAL_TIM_Base_Start(&htim4);
    HAL_TIM_Base_Start(&htim5);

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
        m->htim_pwm->Instance->CCMR1 &= ~TIM_CCMR1_OC1PE;
        __HAL_TIM_SET_COMPARE(m->htim_pwm, m->pwm_channel, 0);
        m->htim_pwm->Instance->CCMR1 |= TIM_CCMR1_OC1PE;
        return;
    }
    if (freq_hz > 100000) freq_hz = 100000;
    if (freq_hz < 15)     freq_hz = 15;

    uint32_t old_ccr = __HAL_TIM_GET_COMPARE(m->htim_pwm, m->pwm_channel);
    uint32_t arr = (1000000 / freq_hz) - 1;

    __HAL_TIM_SET_AUTORELOAD(m->htim_pwm, arr);
    __HAL_TIM_SET_COMPARE(m->htim_pwm, m->pwm_channel, arr / 2);

    // 仅从停止→启动时，强制加载一次（避免等待旧 ARR 溢出的长延迟）
    if (old_ccr == 0)
    {
        HAL_TIM_GenerateEvent(m->htim_pwm, TIM_EVENTSOURCE_UPDATE);
        // GenerateEvent 会通过 TRGO 让从计数器多数 1 个脉冲
        // 重新读取计数器消除这个误差
        m->last_cnt = __HAL_TIM_GET_COUNTER(m->htim_counter);
    }
}

// ==========================================
// 3. 从硬件计数器更新脉冲数
// ==========================================
static void Motor_UpdatePulses(Motor_t *m)
{
    uint16_t cnt   = __HAL_TIM_GET_COUNTER(m->htim_counter);
    uint16_t delta = cnt - m->last_cnt;
    m->last_cnt    = cnt;
    m->pulse_count += delta;
}

// ==========================================
// 快速整数开方算法（纯位运算，无乘除，极快）
// 用于精确计算抛物线减速速度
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
            HAL_GPIO_WritePin(m->dir_port, m->dir_pin, GPIO_PIN_SET);    // 正转=高
        else if(m->direction == 2)
            HAL_GPIO_WritePin(m->dir_port, m->dir_pin, GPIO_PIN_RESET);  // 反转=低
    } else {
        // 停止或空挡时，方向引脚保持低电平
        HAL_GPIO_WritePin(m->dir_port, m->dir_pin, GPIO_PIN_RESET);
    }

    // 输出到硬件
    Motor_SetFreq(m, m->current_speed);
}

// ==========================================
// 5. 电机总任务（每 1ms 由 task0 调用）
// ==========================================
void Motor_Task(void)
{
    // --- 脉冲模式启动 ---
    if (flag_pulse_run)
    {
        flag_pulse_run = 0;

        uint8_t all_idle = 1;
        uint8_t all_have_dir = 1;
        for (int i = 0; i < MOTOR_COUNT; i++) {
            if (motors[i].run_state != RUN_IDLE) all_idle = 0;
            if (motors[i].direction == 0) all_have_dir = 0;
        }

        if (all_idle && all_have_dir)
        {
            for (int i = 0; i < MOTOR_COUNT; i++)
            {
                motors[i].mode          = MODE_PULSE;
                motors[i].run_state     = RUN_ACCEL;
                motors[i].current_speed = motors[i].config->start_speed;
                motors[i].pulse_count   = 0;
                motors[i].last_cnt      = __HAL_TIM_GET_COUNTER(motors[i].htim_counter);
                motors[i].decel_initial_rem   = 0;
                motors[i].decel_initial_speed = 0;
            }
            UART_printf(&huart1, "[Motor] Pulse Start\r\n");
        }
        else if (!all_have_dir)
        {
            UART_printf(&huart1, "[Motor] Error: Direction not set!\r\n");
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
