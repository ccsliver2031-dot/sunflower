/**
 * @file    os_c.c
 * @brief   轻量级协作式任务调度器
 *
 * 原理：
 *   SysTick 中断每 1ms 调用 os_tick()，将 task_delay[] 各项减 1。
 *   主循环轮询 task[] 数组，当 task_delay[i]==0 时执行对应任务，
 *   任务执行完自行设置下次延迟（如 task_delay[0] = 1 表示 1ms 后再执行）。
 *   每次只执行一个任务后 break，保证高优先级任务优先被调度。
 *
 * 任务优先级（由数组下标决定，越小越优先）：
 *   [0] 1ms   - 电机驱动 + GPIO扫描
 *   [1] 10ms  - HMI 状态机
 *   [2] 20ms  - 预留
 *   [3] 50ms  - 屏幕刷新
 *   [4] 100ms - 预留
 *   [5] 1000ms - LED 心跳
 */
#include "os_cfg.h"

volatile uint32_t task_delay[MAX_TASK];

// OS 初始化
void os_init(void)
{
    uint8_t i;
    for(i = 0; i < MAX_TASK; i++) 
    {
        task_delay[i] = 0;
    }
    // 注意：STM32 的滴答定时器在 HAL_Init() 时已经配置好了，这里不需要再配寄存器。
}

void run(void (*ptask)(void))
{ 
   (*ptask)(); 
}

// OS 滴答心跳（每次减1）
void os_tick(void)
{
    uint8_t i;
    for(i = 0; i < MAX_TASK; i++) 
    {
        if(task_delay[i]) 
        {
            task_delay[i]--; 
        }
    }
}