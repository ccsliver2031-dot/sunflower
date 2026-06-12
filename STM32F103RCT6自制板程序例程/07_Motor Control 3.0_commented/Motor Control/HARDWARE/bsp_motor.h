/**
 * @file    bsp_motor.h
 * @brief   三轴步进电机驱动模块 - 头文件
 *
 * 定义内容：
 *   - Motor_t 结构体（单电机运行时数据）
 *   - 运行状态常量（RUN_IDLE/ACCEL/CONST/DECEL）
 *   - 工作模式常量（MODE_NONE/THROTTLE/PULSE）
 *   - 查询接口和方案接口函数声明
 */
#ifndef __BSP_MOTOR_H
#define __BSP_MOTOR_H

#include "main.h"
#include "bsp_hmi.h"  // MotorConfig_t

#define MOTOR_COUNT 3

// 运行状态（switch-case 用）
#define RUN_IDLE   0
#define RUN_ACCEL  1
#define RUN_CONST  2
#define RUN_DECEL  3

// 工作模式
#define MODE_NONE     0
#define MODE_THROTTLE 1
#define MODE_PULSE    2

// ==========================================
// 单个电机运行时数据
// ==========================================
typedef struct {
    // --- 硬件绑定 ---
    TIM_HandleTypeDef *htim_pwm;
    uint32_t           pwm_channel;
    TIM_HandleTypeDef *htim_counter;
    GPIO_TypeDef      *dir_port;
    uint16_t           dir_pin;

    // --- 配置 ---
    MotorConfig_t     *config;

    // --- 运行时 ---
    uint8_t  run_state;      // 0=IDLE, 1=ACCEL, 2=CONST, 3=DECEL
    uint8_t  mode;           // 0=NONE, 1=THROTTLE, 2=PULSE
    uint8_t  direction;      // 0=空挡, 1=正转, 2=反转
    int32_t  current_speed;  // 当前频率 (Hz)
    uint32_t pulse_count;    // 累计脉冲数
    uint16_t last_cnt;       // 上次计数器读数
    uint32_t decel_initial_rem;   // 开始减速时的剩余脉冲数
    uint32_t decel_initial_speed; // 开始减速时的初始速度

    // --- Motor_Set/Stop 用 ---
    int32_t  decel;           // 减速度
    uint8_t  stopping;        // Motor_Stop 标志（1=正在减速停止）
} Motor_t;

extern Motor_t motors[MOTOR_COUNT];

// ==========================================
// 函数接口
// ==========================================
void Motor_Init(void);
void Motor_Task(void);    // 每 1ms 调用

int32_t  Motor_GetSpeed(uint8_t id);
uint32_t Motor_GetPulses(uint8_t id);

// ==========================================
// 老师方案接口（新增，不改动原有逻辑）
// ==========================================
void Motor_Set(uint8_t id, uint8_t dir, uint32_t pulses,
               int32_t start_spd, int32_t accel, int32_t decel, int32_t max_spd);
void Motor_Stop(uint8_t id);
void Motor_SetSpeed(uint8_t id, int32_t spd);
void Motor_Dive(uint8_t id);

#endif
