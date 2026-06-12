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