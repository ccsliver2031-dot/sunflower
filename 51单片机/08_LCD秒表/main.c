#include "os_cfg.h"
#include "key.h"
#include "LCD.h"


sbit TEST_PIN = P1^0;


// 引入 os_c.c 中的变量
extern unsigned int task_delay[MAX_TASK];

// ==========================================
// [任务0] 输入与逻辑处理 (10ms)
// ==========================================
void task_input_logic(void)
{
    Key_Scan_Task(); // 1. 扫按键
    Logic_Update();  // 2. 算逻辑
    
    task_delay[0] = 10; // 10ms 周期
}

// ==========================================
// [任务1] 秒表核心计时 (100ms)
// ==========================================
void task_stopwatch_tick(void)
{
    // 如果处于运行状态，计数器增加
    if (is_counting == 1) {
        counting++;
        if (counting > 999) counting = 0; // 最大99.9秒
    }
    
    // 精度控制：100ms 加一次，代表 0.1秒
    task_delay[1] = 100; 
}

// ==========================================
// [任务2] LCD 显示刷新 (200ms)
// ==========================================
void task_lcd_refresh(void)
{
    // 第一行：显示状态
    LCD_ShowString(0, 0, "State:");
    if (SYSMODE == MODE_IDLE) LCD_ShowString(7, 0, "IDLE");
    if (SYSMODE == MODE_RUN)  LCD_ShowString(7, 0, "RUN ");
    if (SYSMODE == MODE_STOP) LCD_ShowString(7, 0, "STOP");
    
    // 第二行：显示时间 (格式 00.0)
    LCD_ShowString(0, 1, "Time :");
    
    // 显示整数部分
    LCD_Show_Num(7, 1, counting / 10, 2);
    
    // 显示小数点
    LCD_ShowString(9, 1, ".");
    
    // 显示小数部分
    LCD_Show_Num(10, 1, counting % 10, 1);
    
    task_delay[2] = 200; // 200ms 刷新一次屏幕
}

// 任务列表
void (* code task[])() = {
    task_input_logic,    // Task 0
    task_stopwatch_tick, // Task 1
    task_lcd_refresh     // Task 2
};

void main(void)
{
    unsigned char i;
	// 初始化测试引脚
    TEST_PIN = 0;
    
    // 硬件初始化
    os_timer0_init();
    LCD_Init();
    
    EA = 1; // 开总中断
    
    while(1)
    {
        for(i=0; i < MAX_TASK; i++)
        {
            if (task_delay[i] == 0) 
            {
							// --- [性能测量开始] ---
                TEST_PIN = 1; // 拉高：表示 CPU 开始干活了
                run(task[i]);
							// --- [性能测量结束] ---
                TEST_PIN = 0; // 拉低：表示 CPU 干完活了，准备休息
                break;
            }
        }
    }
}