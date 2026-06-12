#include "reg51.h"
#include "os_cfg.h"

// 引入所有模块头文件
#include "key.h"
#include "lcd1602.h"
#include "ds1302.h"
#include "ds18b20.h"
#include "eeprom.h"

// === 硬件引脚定义 ===
// 请根据你的原理图确认蜂鸣器引脚，A2板通常是 P1.5 或 P2.3
sbit BEEP = P1^5; 

// === 全局变量 ===
int current_temp = 0;       // 当前温度 (放大10倍，例255=25.5度)
// 任务函数声明
void task0(void); // 按键扫描
void task1(void); // 显示刷新
void task2(void); // 传感器读取
void task3(void); // 逻辑控制(报警)

// 任务列表定义 (必须与 os_cfg.h 中的 MAX_TASK 对应)
void (* code task[])() = {task0, task1, task2, task3};

// === 主函数 ===
void main(void)
{
    // 1. 硬件初始化
    BEEP = 1;           // 蜂鸣器默认关闭
    LCD_Init();         // 屏幕初始化
    DS1302_Init();      // 时钟初始化
    I2C_Init();         // EEPROM I2C初始化
    os_timer0_init();   // 调度器定时器初始化

    // 2. 加载用户设置 (掉电存储)
    System_Load_Settings(); 

    // 3. 首次读取数据 (避免开机显示 00:00 或 0.0C)
    DS1302_ReadTime(Time_Buf);
    current_temp = DS18B20_ReadTemp(); // 第一次读取可能为85，可忽略或再读一次
    
    // 4. 欢迎界面 (可选)
    LCD_ShowString(1, 1, "System Init...");
    LCD_ShowString(1, 2, "Please Wait...");
    
    // 5. 开启中断，启动系统
    EA = 1; 

    // 6. 调度器循环
    while(1)
    {
        unsigned char i;
        for(i=0; i<MAX_TASK; i++) 
        {
            if (task_delay[i] == 0) 
            {
                run(task[i]); // 运行任务
                break;        // 每次循环只运行一个任务，保证实时性
            }
        }
    }
}

// === Task 0: 人机交互 (按键扫描) ===
// 建议频率: 50Hz (20ms)
void task0(void)
{   
    Key_Scan(); // 执行按键状态机
    
    // 设置下一次执行延时
    // TIME_PER_SEC = 200,  200/50 = 4 ticks
    task_delay[0] = TIME_PER_SEC / 50; 
}

// === Task 1: UI 显示刷新 ===
// 建议频率: 5Hz (200ms) - 刷新太快屏幕会闪
void task1(void)
{   
    static bit blink_flag = 0; // 用于光标闪烁
    blink_flag = !blink_flag;  // 每次进入翻转

    LCD_Clear(); // 简单粗暴清屏，防止字符残留 (若屏幕闪烁严重，可改为覆盖刷新)

    switch(System_Mode)
    {
        case MODE_NORMAL: // === 模式一：正常显示 ===
            // 第一行：2025-11-30 10:50:00
            // 为了省位置，建议显示: 25-11-30 10:50:00 (LCD1602只有16格)
            // 或者分两屏，这里按你的要求显示时间
            LCD_ShowNum(1, 1, 20, 2); // "20"
            LCD_ShowNum(3, 1, Time_Buf[6], 2); // 年
            LCD_ShowChar(5, 1, '-');
            LCD_ShowNum(6, 1, Time_Buf[4], 2); // 月
            LCD_ShowChar(8, 1, '-');
            LCD_ShowNum(9, 1, Time_Buf[3], 2); // 日
            
            // 显示时分秒，稍微紧凑一点或者只显示时分
            // 放到行尾: 10:50
            LCD_ShowNum(12, 1, Time_Buf[2], 2);
            LCD_ShowChar(14, 1, ':');
            LCD_ShowNum(15, 1, Time_Buf[1], 2);

            // 第二行：TEM: 25.0 C
            LCD_ShowString(1, 2, "TEM:");
            LCD_ShowFloat(6, 2, current_temp);
            break;

        case MODE_SET_TIME: // === 模式二：设置时间 ===
            LCD_ShowString(1, 1, "Setup Time:");
            // 显示当前调节的值，闪烁提示
            // Time_Buf: [0]秒 [1]分 [2]时 [3]日 [4]月 [5]周 [6]年
            // Edit_Index: 0=年, 1=月, 2=日, 3=时, 4=分, 5=秒
            
            if(Edit_Index == 0 && blink_flag) LCD_ShowString(1, 2, "  ");
            else LCD_ShowNum(1, 2, Time_Buf[6], 2);
            LCD_ShowChar(3, 2, '-');

            if(Edit_Index == 1 && blink_flag) LCD_ShowString(4, 2, "  ");
            else LCD_ShowNum(4, 2, Time_Buf[4], 2);
            LCD_ShowChar(6, 2, '-');

            if(Edit_Index == 2 && blink_flag) LCD_ShowString(7, 2, "  ");
            else LCD_ShowNum(7, 2, Time_Buf[3], 2);
            
            LCD_ShowChar(10, 2, ' ');
            if(Edit_Index == 3 && blink_flag) LCD_ShowString(11, 2, "  ");
            else LCD_ShowNum(11, 2, Time_Buf[2], 2);
            LCD_ShowChar(13, 2, ':');

            if(Edit_Index == 4 && blink_flag) LCD_ShowString(14, 2, "  ");
            else LCD_ShowNum(14, 2, Time_Buf[1], 2);
            break;

        case MODE_SET_TEMP: // === 模式三：设置报警温度 ===
            LCD_ShowString(1, 1, "Alarm Temp Set:");
            // 显示 Alarm at : xx.x C
            LCD_ShowString(1, 2, "Limit:");
            LCD_ShowFloat(7, 2, Alarm_Temp_Limit);
            break;

        case MODE_SET_CLOCK: // === 模式四：设置闹钟 ===
            LCD_ShowString(1, 1, "CLOCK AT:");
            // 第二行 10:00
            // Edit_Index: 0=时, 1=分
            if(Edit_Index == 0 && blink_flag) LCD_ShowString(1, 2, "  ");
            else LCD_ShowNum(1, 2, Alarm_Clock_H, 2);
            
            LCD_ShowChar(3, 2, ':');
            
            if(Edit_Index == 1 && blink_flag) LCD_ShowString(4, 2, "  ");
            else LCD_ShowNum(4, 2, Alarm_Clock_M, 2);
            
            LCD_ShowString(7, 2, " ON");
            break;
    }

    task_delay[1] = TIME_PER_SEC / 5; 
}

// === Task 2: 传感器数据读取 ===
// 建议频率: 1Hz - 2Hz (太快DS18B20转换不过来)
void task2(void)
{   
    // 1. 读取RTC时间
    DS1302_ReadTime(Time_Buf);
    
    // 2. 读取温度 (非阻塞模式：读上次结果 -> 启动新转换)
    current_temp = DS18B20_ReadTemp();
    
    task_delay[2] = TIME_PER_SEC / 2; // 500ms
}

// === Task 3: 逻辑控制 & 报警系统 ===
// 建议频率: 10Hz (100ms)
void task3(void)
{   
    static bit temp_alarm_state = 0; // 记录是否已经触发过温度报警记录
    unsigned char current_hour = Time_Buf[2];
    unsigned char current_min  = Time_Buf[1];
    unsigned char current_sec  = Time_Buf[0];

    // --- 1. 温度报警逻辑 ---
    if (current_temp > Alarm_Temp_Limit)
    {
        BEEP = 0; // 鸣叫 (假设低电平触发)
        
        // 记录功能：仅在刚超过阈值的那一刻记录(上升沿)
        if (temp_alarm_state == 0)
        {
            temp_alarm_state = 1; // 锁定，防止重复记录
            System_Record_Alarm(Time_Buf, current_temp); // 写入EEPROM
        }
    }
    else
    {
        // 温度恢复正常
        if (temp_alarm_state == 1) temp_alarm_state = 0; // 复位状态
        // 这里不直接关蜂鸣器，因为下面闹钟也要用
    }

    // --- 2. 闹钟逻辑 ---
    // 匹配 时:分 且 秒为0 (响一分钟)
    if (current_hour == Alarm_Clock_H && current_min == Alarm_Clock_M)
    {
        // 可以让蜂鸣器滴滴响，或者常响
        // 这里简单处理：秒数为偶数响，奇数停 (滴-滴-滴)
        if (current_sec % 2 == 0) BEEP = 0; 
        else BEEP = 1;
    }
    else
    {
        // 如果温度也没报警，则关闭蜂鸣器
        if (current_temp <= Alarm_Temp_Limit) BEEP = 1; 
    }

    task_delay[3] = TIME_PER_SEC / 10; // 100ms
}