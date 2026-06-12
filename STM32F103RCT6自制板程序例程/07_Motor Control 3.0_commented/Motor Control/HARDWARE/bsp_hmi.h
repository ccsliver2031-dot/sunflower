/**
 * @file    bsp_hmi.h
 * @brief   HMI 串口屏通信模块 - 头文件
 *
 * 定义内容：
 *   - MotorConfig_t 结构体（电机配置参数：速度/加速度/脉冲数）
 *   - ParamReadItem_t / ParamReader_t（表驱动参数读取状态机）
 *   - 业务标志位（油门/脉冲/参数保存）
 *   - HMI 通信函数声明
 */
#ifndef __BSP_HMI_H
#define __BSP_HMI_H

#include "main.h"

// ==========================================
// 接收缓冲区
// ==========================================
#define HMI_RX_BUF_SIZE 128

extern uint8_t  hmi_rx_buf[HMI_RX_BUF_SIZE];
extern uint16_t hmi_rx_len;
extern volatile uint8_t hmi_rx_flag;

// ==========================================
// 电机配置参数结构体
// ==========================================
typedef struct {
    int32_t  max_speed;     // 电机频率   (control 4)
    int32_t  start_speed;   // 起步速度   (control 5)
    int32_t  accel;         // 加速度     (control 6)
    uint32_t set_pulses;    // 脉冲数     (control 3)
} MotorConfig_t;

extern MotorConfig_t M1_Config, M2_Config, M3_Config;

// ==========================================
// 参数读取器（表驱动状态机）
// ==========================================
typedef struct {
    uint16_t screen_id;
    uint16_t control_id;
    void    *target_var;    // 指向目标变量
    uint8_t  is_uint32;     // 1=uint32_t, 0=int32_t
} ParamReadItem_t;

typedef struct {
    const ParamReadItem_t *table;
    uint8_t  total_steps;
    uint8_t  current_step;
    uint8_t  phase;          // 0=发送查询, 1=等待回复
    uint32_t wait_timer;
    uint8_t  active;         // 是否正在工作
} ParamReader_t;

// ==========================================
// 业务标志位
// ==========================================
extern volatile uint8_t flag_throttle;     // D2=1 按下, D1=0 松开
extern volatile uint8_t flag_pulse_run;    // D3=1 指定脉冲运行
extern volatile uint8_t flag_read_m1;      // C1 M1 配置确认
extern volatile uint8_t flag_read_m2;      // C2 M2 配置确认
extern volatile uint8_t flag_read_m3;      // C3 M3 配置确认

// ==========================================
// 函数声明
// ==========================================
void HMI_Init(void);
void HMI_Send_Cmd(uint8_t *cmd, uint16_t len);
void HMI_Switch_Screen(uint16_t screen_id);
void HMI_Update_Text(uint16_t screen_id, uint16_t control_id, char *str);
void HMI_Update_Speed(uint16_t screen_id, uint16_t control_id, int32_t val);
void HMI_Update_Pulse(uint16_t screen_id, uint16_t control_id, uint32_t val);

// HMI 状态机管理（由 task1_hmi 每 10ms 调用）
void Task_HMI_Manager(void);

#endif