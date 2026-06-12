

#include <reg52.h>   // 使用 Keil 标准 8052 头文件
#include <intrins.h> // _nop_() 函数需要


// 按键 (低电平有效)
sbit K1 = P3^1; // K1键
sbit K2 = P3^0; // K2键
sbit K3 = P3^2; // K3键

// 数码管位选 (P2.2, P2.3, P2.4)
// 译码器地址引脚: P2.2=A, P2.3=B, P2.4=C
// Y0 (右1, 个位) = CBA=000
// Y1 (右2, 十位) = CBA=001
// Y2 (右3, 百位) = CBA=010

// P0口: 段选 a-g, dp (P0.7 = dp)


sfr IAP_DATA    = 0xC2;
sfr IAP_ADDRH   = 0xC3;
sfr IAP_ADDRL   = 0xC4;
sfr IAP_CMD     = 0xC5;
sfr IAP_TRIG    = 0xC6;
sfr IAP_CONTR   = 0xC7;

#define IAP_ENABLE_CMD  0x82 
#define IAP_READ_CMD    0x01
#define IAP_WRITE_CMD   0x02
#define IAP_ERASE_CMD   0x03
#define EEPROM_ADDR     0x0400 

void IapIdle() {
    IAP_CONTR = 0; IAP_CMD = 0; IAP_TRIG = 0;
    IAP_ADDRH = 0x80; IAP_ADDRL = 0;
}
unsigned char IapReadByte(unsigned int addr) {
    unsigned char dat;
    EA = 0; 
    IAP_CONTR = IAP_ENABLE_CMD; IAP_CMD = IAP_READ_CMD;
    IAP_ADDRL = addr; IAP_ADDRH = addr >> 8;
    IAP_TRIG = 0x5A; IAP_TRIG = 0xA5; _nop_();
    dat = IAP_DATA;
    IapIdle();
    EA = 1; 
    return dat;
}
void IapWriteByte(unsigned int addr, unsigned char dat) {
    EA = 0;
    IAP_CONTR = IAP_ENABLE_CMD; IAP_CMD = IAP_WRITE_CMD;
    IAP_ADDRL = addr; IAP_ADDRH = addr >> 8;
    IAP_DATA = dat;
    IAP_TRIG = 0x5A; IAP_TRIG = 0xA5; _nop_();
    IapIdle();
    EA = 1;
}
void IapEraseSector(unsigned int addr) {
    EA = 0;
    IAP_CONTR = IAP_ENABLE_CMD; IAP_CMD = IAP_ERASE_CMD;
    IAP_ADDRL = addr; IAP_ADDRH = addr >> 8;
    IAP_TRIG = 0x5A; IAP_TRIG = 0xA5; _nop_();
    IapIdle();
    EA = 1;
}


// --- 数码管码表 (共阴极) ---
unsigned char code SegCode[] = { 
    // 0-9,   a,    b,    - (dash)
    0x3F, 0x06, 0x5B, 0x4F, 0x66, 0x6D, 0x7D, 0x07, 0x7F, 0x6F, // 0-9
    0x77, 0x7C, 0x40 
};
#define SEG_A (10)
#define SEG_B (11)
#define SEG_DASH (12)

// --- 状态机定义 ---
enum { MODE_TIMER, MODE_SETTINGS }; 
enum { SETTING_A, SETTING_B };      
// V12: TimerB 内部状态
enum { 
    TIMER_IDLE,           // 待机
    TIMER_A_HOLD,         // 阶段A (K3按住)
    TIMER_B_COUNTING,     // 阶段B (自动计时)
    TIMER_B_PAUSED_A_HOLD // 阶段B暂停, 正在计时A (K3按住)
}; 

// --- 核心参数 (V7: 默认值 A=2, B=15) ---
unsigned int param_a = 2; // V10: 激活时间 (单位: 秒)
unsigned int param_b = 15; // V10: 计时时间 (单位: 秒)

// --- 全局状态变量 ---
unsigned char SysMode = MODE_TIMER;
unsigned char SettingMode = SETTING_A;
unsigned char TimerMode = TIMER_IDLE; // V12: TimerB 状态
bit isCounting = 0; // T0 中断是否执行--

// --- 倒计时专用变量 ---
unsigned int Countdown_A_val = 0;
unsigned int Countdown_B_val = 0;
unsigned int Countdown_B_Paused_val = 0; // V12: 暂停B时的值

// --- 显示相关 ---
// 逻辑顺序: [0]=百位(Y2), [1]=十位(Y1), [2]=个位(Y0)
unsigned char Display_Buffer[3] = {0, 0, 0}; 
unsigned char Display_Dot_Mask = 0; // 0x02 = 十位(Y1)带点
unsigned int flash_timer = 0; 

// --- 按键状态定义 (V6 逻辑) ---
enum {
    KEY_STATE_IDLE = 0,     // 0. 弹起
    KEY_STATE_DEBOUNCE,   // 1. 消抖
    KEY_STATE_WAIT_RELEASE, // 2. (K1) 等待释放或长按
    KEY_STATE_WAIT_REPEAT,  // 3. (K2,K3-Settings) 等待释放或连发
    KEY_STATE_REPEAT,       // 4. 连发中
    KEY_STATE_LONG_HELD,  // 5. 长按已触发
    KEY_STATE_TIMER_WAIT,   // V9: K3在计时模式下
    KEY_STATE_TIMER_START_WAIT // V19: K3 启动计时等待
};

// --- 按键变量 (V15: 修复 int 溢出) ---
volatile unsigned char K1_State = KEY_STATE_IDLE;
volatile unsigned char K2_State = KEY_STATE_IDLE;
volatile unsigned char K3_State = KEY_STATE_IDLE;
volatile unsigned long K1_Timer = 0; // ** V15 修复: 32位 **
volatile unsigned long K2_Timer = 0; // ** V15 修复: 32位 **
volatile unsigned long K3_Timer = 0; // ** V15 修复: 32位 **

// --- 按键标志 (中断置位，主循环清零) ---
volatile bit K1_Short_Flag = 0; 
volatile bit K2_Short_Flag = 0; 
volatile bit K3_Short_Flag = 0; // V9: K3 按下事件
volatile bit K1_Long_Flag = 0;  
volatile bit K3_Long_Flag = 0;  // V9: K3 达到 param_a 事件
volatile bit K3_Release_Flag = 0; // V9: K3 松开事件
volatile bit A_Finished_Flag = 0; // V12: A 计时完成
volatile bit B_Finished_Flag = 0; // V12: B 计时完成

// --- 按键时序 (V19: 优化启动) ---
#define KEY_DEBOUNCE_TIME   20   // 20ms 消抖
#define KEY_START_TIME      200  // ** V19: 200ms (0.2s) 启动计时 **
#define KEY_LONG_PRESS_TIME 400  // 400ms (0.4s) 触发模式切换/连发
#define KEY_REPEAT_RATE     80   // 80ms (0.08s) 连续触发间隔


void Init_Timer0();
void Save_Params_To_EEPROM();
void Load_Params_From_EEPROM();
void Key_Scan_ISR();
void Display_Scan_ISR();
void Logic_Update();
void Display_Update();


void main() {
    Load_Params_From_EEPROM(); // 1. 上电加载参数
    Init_Timer0();             // 2. 启动 1ms 定时器

    while(1) {
        Logic_Update();     // 3. 核心逻辑状态机
        Display_Update();   // 4. 更新显示缓冲区
    }
}



void Logic_Update() {
    
    // --- V14: K1 逻辑 (FIXED) ---
    if (K1_Long_Flag) {
        K1_Long_Flag = 0; // 消耗标志
        
        // V5: 优先中断功能 (K1 紧急停止)
        if (SysMode == MODE_TIMER && TimerMode != TIMER_IDLE) { // V14: 仅在计时中
            isCounting = 0;       
            Countdown_A_val = 0;  
            Countdown_B_val = 0;
            TimerMode = TIMER_IDLE; // 强制返回待机
            return; // 跳过本轮剩余的逻辑
        } 
        // --- K1 长按 (正常模式切换) ---
        else {
            if (SysMode == MODE_TIMER) {
                SysMode = MODE_SETTINGS;
                SettingMode = SETTING_A; 
            } else {
                SysMode = MODE_TIMER;
                Save_Params_To_EEPROM(); 
            }
        }
    }

    // --- 分模式处理 ---
    switch (SysMode) {
        
        // --- V12: TimerB 状态机 ---
        case MODE_TIMER:
            switch (TimerMode) {
                
                case TIMER_IDLE: // 待机
                    // V17: K3 启动使用 KEY_START_TIME (200ms)
                    if (K3_Long_Flag) {
                        K3_Long_Flag = 0; 
                        TimerMode = TIMER_A_HOLD;
                        Countdown_A_val = param_a * 10; 
                        isCounting = 1; // 启动 T0 计时 (A)
                        // ** V18 修复: 必须设置 K3_Is_Held **
                        // (K3_Is_Held 在 K3_Scan 中被设置了)
                    }
                    break;
                    
                case TIMER_A_HOLD: // 阶段A (K3按住)
                    // 检查1: A 计时完成?
                    if (A_Finished_Flag) {
                        A_Finished_Flag = 0;
                        TimerMode = TIMER_B_COUNTING;
                        Countdown_B_val = param_b * 10; // 启动 B
                        isCounting = 1; // 启动 T0 计时 (B)
                    }
                    // 检查2: K3 是否松开 (重置)
                    else if (K3_Release_Flag) {
                        K3_Release_Flag = 0; 
                        TimerMode = TIMER_IDLE;
                        isCounting = 0; // 停止 T0 计时
                    }
                    break;

                case TIMER_B_COUNTING: // 阶段B (自动计时)
                    // 检查1: B 计时完成?
                    if (B_Finished_Flag) {
                        B_Finished_Flag = 0;
                        TimerMode = TIMER_IDLE; // 返回待机
                    }
                    // 检查2: K3 是否按下 (暂停)
                    else if (K3_Short_Flag) {
                        K3_Short_Flag = 0; 
                        TimerMode = TIMER_B_PAUSED_A_HOLD;
                        Countdown_B_Paused_val = Countdown_B_val; // 保存 B (13s)
                        Countdown_B_val = 0; // 清空 B 计时器
                        Countdown_A_val = param_a * 10; // 加载 A (2s)
                        isCounting = 1; // 启动 T0 计时 (A)
                    }
                    break;
                    
                case TIMER_B_PAUSED_A_HOLD: // 阶段B暂停, 正在计时A (K3按住)
                    // 检查1: A 计时完成 (重置B)
                    if (A_Finished_Flag) {
                        A_Finished_Flag = 0;
                        TimerMode = TIMER_B_COUNTING;
                        Countdown_B_val = param_b * 10; // 重置 B (15s)
                        isCounting = 1; // 启动 T0 计时 (B)
                    }
                    // 检查2: K3 是否松开 (恢复B)
                    else if (K3_Release_Flag) {
                        K3_Release_Flag = 0; 
                        TimerMode = TIMER_B_COUNTING;
                        Countdown_A_val = 0; // 停止 A
                        Countdown_B_val = Countdown_B_Paused_val; // 恢复 B (13s)
                        isCounting = 1; // 启动 T0 计时 (B)
                    }
                    break;
            }
            break; // 结束 MODE_TIMER
            
        // Settings 状态机
        case MODE_SETTINGS:
            if (K1_Short_Flag) {
                K1_Short_Flag = 0; 
                SettingMode = (SettingMode == SETTING_A) ? SETTING_B : SETTING_A;
            }
            
            if (SettingMode == SETTING_A) {
                if (K2_Short_Flag) { 
                    K2_Short_Flag = 0; 
                    if (param_a < 99) param_a++; 
                }
                if (K3_Short_Flag) { 
                    K3_Short_Flag = 0; 
                    if (param_a > 0) param_a--; 
                }
            } else { // SETTING_B
                if (K2_Short_Flag) { 
                    K2_Short_Flag = 0;
                    if (param_b < 99) param_b++; 
                }
                if (K3_Short_Flag) { 
                    K3_Short_Flag = 0;
                    if (param_b > 0) param_b--; 
                }
            }
            break; // 结束 MODE_SETTINGS
    }
    
    // --- 清除所有未处理的标志 ---
    K1_Short_Flag = 0; 
    K2_Short_Flag = 0;
    K3_Short_Flag = 0;
    K3_Long_Flag = 0;
    K3_Release_Flag = 0;
    A_Finished_Flag = 0;
    B_Finished_Flag = 0;
}


void Display_Update() {
    Display_Dot_Mask = 0x00; 

    switch (SysMode) {
        case MODE_TIMER:
            //  在 A 阶段 或 B暂停A阶段，都显示 A
            if (TimerMode == TIMER_A_HOLD || TimerMode == TIMER_B_PAUSED_A_HOLD)
            {
                Display_Buffer[0] = SegCode[SEG_A]; 
                if (Countdown_A_val >= 100) { 
                    unsigned char int_part = Countdown_A_val / 10;
                    Display_Buffer[1] = SegCode[int_part / 10]; 
                    Display_Buffer[2] = SegCode[int_part % 10]; 
                } else { 
                    Display_Buffer[1] = SegCode[Countdown_A_val / 10]; 
                    Display_Buffer[2] = SegCode[Countdown_A_val % 10]; 
                    Display_Dot_Mask = 0x02; // "aX.Y"
                }
            }
            //  在 B 计时阶段，显示 B
            else if (TimerMode == TIMER_B_COUNTING)
            {
                Display_Buffer[0] = SegCode[SEG_B]; 
                if (Countdown_B_val >= 100) { 
                    unsigned char int_part = Countdown_B_val / 10;
                    Display_Buffer[1] = SegCode[int_part / 10]; 
                    Display_Buffer[2] = SegCode[int_part % 10]; 
                } else { 
                    Display_Buffer[1] = SegCode[Countdown_B_val / 10]; 
                    Display_Buffer[2] = SegCode[Countdown_B_val % 10]; 
                    Display_Dot_Mask = 0x02; // "bX.Y"
                }
            }
            //  待机状态，显示 b0.0
            else // (TimerMode == TIMER_IDLE)
            {
                Display_Buffer[0] = SegCode[SEG_B];
                Display_Buffer[1] = SegCode[0];
                Display_Buffer[2] = SegCode[0];
                Display_Dot_Mask = 0x02; // "b0.0"
            }
            break;
            
        case MODE_SETTINGS:
            // 逻辑 (正确)
            if (SettingMode == SETTING_A) {
                Display_Buffer[0] = SegCode[SEG_A];
                if (param_a >= 10) { 
                    Display_Buffer[1] = SegCode[param_a / 10];
                    Display_Buffer[2] = SegCode[param_a % 10];
                } else { 
                    Display_Buffer[1] = SegCode[param_a];
                    Display_Buffer[2] = SegCode[0];
                    Display_Dot_Mask = 0x02; // "aX.0"
                }
            } else { // SETTING_B
                Display_Buffer[0] = SegCode[SEG_B];
                if (param_b >= 10) { 
                    Display_Buffer[1] = SegCode[param_b / 10];
                    Display_Buffer[2] = SegCode[param_b % 10];
                } else { 
                    Display_Buffer[1] = SegCode[param_b];
                    Display_Buffer[2] = SegCode[0];
                    Display_Dot_Mask = 0x02; // "bX.0"
                }
            }
            break;
    }
}



void Init_Timer0() {
    TMOD &= 0xF0; 
    TMOD |= 0x01; // T0 模式1 (16位)
    TH0 = (65536 - 1000) / 256; 
    TL0 = (65536 - 1000) % 256;
    ET0 = 1; 
    TR0 = 1; 
    EA = 1;  
}


void Timer0_ISR() interrupt 1 {
    // 1. T0 重装
    TH0 = (65536 - 1000) / 256; 
    TL0 = (65536 - 1000) % 256;
    
    // 2. 按键扫描
    Key_Scan_ISR(); 
    
    // 3. 数码管扫描
    Display_Scan_ISR();
    
    // 4. 闪烁计时器
    if (SysMode == MODE_SETTINGS) {
        if (++flash_timer >= 600) { 
            flash_timer = 0;
        }
    } else {
        flash_timer = 0; 
    }

    // 5. 倒计时心跳 (100ms)
    { 
        static unsigned int countdown_100ms_timer = 0; 
        
        if (isCounting) {
            if (++countdown_100ms_timer >= 100) { 
                countdown_100ms_timer = 0;
                
                if (Countdown_A_val > 0) {
                    Countdown_A_val--;
                    if (Countdown_A_val == 0) { 
                        isCounting = 0; // 停止 T0 计时
                        A_Finished_Flag = 1; // 报告主循环: A 完成
                        
                   
                        if (K3 == 0) {
                            K3_State = KEY_STATE_LONG_HELD;
                        } else {
                            K3_State = KEY_STATE_IDLE;
                        }
                    }
                }
                else if (Countdown_B_val > 0) {
                    Countdown_B_val--;
                    if (Countdown_B_val == 0) { // B 结束
                        isCounting = 0; // 停止 T0 计时
                        B_Finished_Flag = 1; // 报告主循环: B 完成
                        K3_State = KEY_STATE_IDLE; // 确保重置
                    }
                }
            }
        } else {
            countdown_100ms_timer = 0;
        }
    }
}


void Display_Scan_ISR() {
    static unsigned char scan_index = 0; 
    // P2_Mask: 1110 0011 (0xE3) - 保留 P2.0,1,5,6,7, 只操作 P2.2,3,4
    unsigned char P2_Mask = 0xE3; 
    unsigned char P2_Address = 0x00;
    
    // 1. 关断所有位选 (防鬼影)
    P0 = 0x00; 

    // 2. 闪烁逻辑
    if (SysMode == MODE_SETTINGS && flash_timer >= 300) {
        P2 = P2 & P2_Mask; // 熄灭, 确保译码器地址为 000
        return; 
    }

    // 3. 选通点亮 (P2.4=C, P2.3=B, P2.2=A)
    switch(scan_index) {
        case 0: // 显示百位 (Buffer[0]) -> 映射到 Y2 (CBA=010)
            P0 = Display_Buffer[0];
            if (Display_Dot_Mask & 0x04) P0 |= 0x80; // (逻辑占位)
            P2_Address = 0x08; // (0000 1000) P2.3=1
            break;
        case 1: // 显示十位 (Buffer[1]) -> 映射到 Y1 (CBA=001)
            P0 = Display_Buffer[1];
            if (Display_Dot_Mask & 0x02) P0 |= 0x80; // (P0.7 = DP)
            P2_Address = 0x04; // (0000 0100) P2.2=1
            break;
        case 2: // 显示个位 (Buffer[2]) -> 映射到 Y0 (CBA=000)
            P0 = Display_Buffer[2];
            if (Display_Dot_Mask & 0x01) P0 |= 0x80; // (逻辑占位)
            P2_Address = 0x00; // (0000 0000)
            break;
    }
    
    P2 = (P2 & P2_Mask) | P2_Address;
    
    if (++scan_index > 2) scan_index = 0;
}


void Key_Scan_ISR() {
    
    //  计时中按键扫描 (K1中断, K3 A/B 扫描) ---
    if (SysMode == MODE_TIMER && TimerMode != TIMER_IDLE) {
        // 1. 屏蔽 K2
        K2_Short_Flag = 0;
        K2_State = KEY_STATE_IDLE;
        
        // 2. 扫描 K1 (允许长按中断)
        K1_Timer++; 
        switch (K1_State) {
            case KEY_STATE_IDLE: 
                if (K1 == 0) { K1_State = KEY_STATE_DEBOUNCE; K1_Timer = 0; }
                break;
            case KEY_STATE_DEBOUNCE:
                if (K1_Timer >= KEY_DEBOUNCE_TIME) {
                    if (K1 == 0) { K1_State = KEY_STATE_WAIT_RELEASE; K1_Timer = 0; }
                    else { K1_State = KEY_STATE_IDLE; }
                }
                break;
            case KEY_STATE_WAIT_RELEASE: 
                if (K1 == 1) { K1_State = KEY_STATE_IDLE; } 
                else if (K1_Timer >= KEY_LONG_PRESS_TIME) { K1_State = KEY_STATE_LONG_HELD; K1_Long_Flag = 1; }
                break;
            case KEY_STATE_LONG_HELD:
                if (K1 == 1) { K1_State = KEY_STATE_IDLE; }
                break;
        }

        // 3. 扫描 K3 
        K3_Timer++;
        switch (K3_State) {
            case KEY_STATE_IDLE: 
                 if (K3 == 0) { K3_State = KEY_STATE_DEBOUNCE; K3_Timer = 0; }
                 break;
            case KEY_STATE_DEBOUNCE:
                if (K3_Timer >= KEY_DEBOUNCE_TIME) { // 20ms
                    if (K3 == 0) { 
                        // K3 按下，无论A或B阶段，都进入 TIMER_WAIT
                        K3_State = KEY_STATE_TIMER_WAIT; 
                        K3_Timer = 0;
                        if (TimerMode == TIMER_B_COUNTING) {
                            K3_Short_Flag = 1; //  触发"按下" (用于暂停) 
                        }
                    } else { K3_State = KEY_STATE_IDLE; }
                }
                break;
            
            case KEY_STATE_TIMER_WAIT: // K3 正按住 (A阶段 或 B暂停A阶段)
                // 修复: K3_Timer 是 long
                if (TimerMode == TIMER_A_HOLD || TimerMode == TIMER_B_PAUSED_A_HOLD) {
                    
                    // 修复: A 阶段的计时器是 A_val
                    // A_Finished_Flag 会在 T0_ISR 中自动设置
                    // 此处我们只关心 K3 松开
                    
                    if (K3 == 1) { // 松开了!
                        K3_State = KEY_STATE_IDLE;
                        K3_Release_Flag = 1; //  触发"松开"
                    }
                    //增加对 A_Finished_Flag 的检查，防止卡住
                    else if (A_Finished_Flag) {
                        K3_State = KEY_STATE_LONG_HELD; // K3 仍在按住，进入 HELD 状态
                    }
                }
                // 新增: K3 在 B 阶段计时时 (刚启动, K3还按着)
                else if (TimerMode == TIMER_B_COUNTING) {
                    if (K3 == 1) {
                        K3_State = KEY_STATE_IDLE;
                    }
                    // (等待松开, 不做任何事, K3_State 保持不变)
                }
                break;
                
            case KEY_STATE_LONG_HELD: // K3 已按住超过 param_a
                if (K3 == 1) { 
                    K3_State = KEY_STATE_IDLE; 
                    K3_Release_Flag = 1; // ** 触发"松开" **
                }
                break;
        }
        
        return; // 扫描完 K1 和 K3 后, 立即返回
    }
    
    // 正常按键扫描 (isCounting == 0, 或 Settings) ---

    // --- 按键 1 (K1) (标准长短按) ---
    K1_Timer++; 
    switch (K1_State) {
        case KEY_STATE_IDLE: 
            if (K1 == 0) { K1_State = KEY_STATE_DEBOUNCE; K1_Timer = 0; }
            break;
        case KEY_STATE_DEBOUNCE:
            if (K1_Timer >= KEY_DEBOUNCE_TIME) {
                if (K1 == 0) { K1_State = KEY_STATE_WAIT_RELEASE; K1_Timer = 0; }
                else { K1_State = KEY_STATE_IDLE; }
            }
            break;
        case KEY_STATE_WAIT_RELEASE: 
            if (K1 == 1) { K1_State = KEY_STATE_IDLE; K1_Short_Flag = 1; } 
            else if (K1_Timer >= KEY_LONG_PRESS_TIME) { K1_State = KEY_STATE_LONG_HELD; K1_Long_Flag = 1; }
            break;
        case KEY_STATE_LONG_HELD: 
            if (K1 == 1) { K1_State = KEY_STATE_IDLE; }
            break;
    }

    // --- 按键 2 (K2) (修复连发手感) ---
    K2_Timer++;
    switch (K2_State) {
        case KEY_STATE_IDLE: 
            if (K2 == 0) { K2_State = KEY_STATE_DEBOUNCE; K2_Timer = 0; }
            break;
        case KEY_STATE_DEBOUNCE: 
            if (K2_Timer >= KEY_DEBOUNCE_TIME) { 
                if (K2 == 0) { 
                    K2_State = KEY_STATE_WAIT_REPEAT; 
                    K2_Timer = 0; 
                    K2_Short_Flag = 1; // 即触发第一次 (修复短按)
                } 
                else { K2_State = KEY_STATE_IDLE; }
            }
            break;
        case KEY_STATE_WAIT_REPEAT: 
            if (K2 == 1) { K2_State = KEY_STATE_IDLE; } 
            else if (K2_Timer >= KEY_LONG_PRESS_TIME) { // 400ms 到了
                K2_State = KEY_STATE_REPEAT; 
                K2_Timer = 0; 
            }
            break;
        case KEY_STATE_REPEAT: 
            if (K2 == 1) { K2_State = KEY_STATE_IDLE; }
            else if (K2_Timer >= KEY_REPEAT_RATE) { // 80ms
                K2_Timer = 0;
                K2_Short_Flag = 1; // 连续触发
            }
            break;
    }

    // --- 按键 3 (K3) 模式切换
    K3_Timer++;
    switch (K3_State) {
        case KEY_STATE_IDLE: 
            if (K3 == 0) { K3_State = KEY_STATE_DEBOUNCE; K3_Timer = 0; }
            break;
        case KEY_STATE_DEBOUNCE:
            if (K3_Timer >= KEY_DEBOUNCE_TIME) { // 20ms
                if (K3 == 0) { 
                    if (SysMode == MODE_SETTINGS) {
                        K3_State = KEY_STATE_WAIT_REPEAT; 
                        K3_Short_Flag = 1; // ** 立即触发第一次 (修复短按) **
                    } else { // V19: 计时模式, 准备长按 (200ms)
                        K3_State = KEY_STATE_TIMER_START_WAIT; // (用于启动)
                    }
                    K3_Timer = 0;
                } 
                else { K3_State = KEY_STATE_IDLE; }
            }
            break;
        
        // K3 在 TIMER 模式 (启动)
        case KEY_STATE_TIMER_START_WAIT: // V19: 新状态
            if (K3 == 1) { K3_State = KEY_STATE_IDLE; /* 短按无效 */ } 
            //修复: K3 启动使用 200ms
            else if (K3_Timer >= KEY_START_TIME) { 
                K3_State = KEY_STATE_LONG_HELD;
                K3_Long_Flag = 1; // 触发长按 (用于启动)
            }
            break;

        // K3 在 SETTINGS 模式
        case KEY_STATE_WAIT_REPEAT: 
             if (K3 == 1) { K3_State = KEY_STATE_IDLE; } 
             else if (K3_Timer >= KEY_LONG_PRESS_TIME) { // 400ms 到了
                K3_State = KEY_STATE_REPEAT; 
                K3_Timer = 0; 
             }
            break;
        case KEY_STATE_REPEAT: 
             if (K3 == 1) { K3_State = KEY_STATE_IDLE; }
             else if (K3_Timer >= KEY_REPEAT_RATE) { // 80ms
                K3_Timer = 0;
                K3_Short_Flag = 1; // 连续触发
             }
            break;

        // K3 在 TIMER 模式 (长按后)
        case KEY_STATE_LONG_HELD: 
            if (K3 == 1) { 
                K3_State = KEY_STATE_IDLE; 
            }
            break;
    }
}



void Save_Params_To_EEPROM() {
    IapEraseSector(EEPROM_ADDR); 
    IapWriteByte(EEPROM_ADDR + 0, (unsigned char)(param_a >> 8));
    IapWriteByte(EEPROM_ADDR + 1, (unsigned char)(param_a & 0xFF));
    IapWriteByte(EEPROM_ADDR + 2, (unsigned char)(param_b >> 8));
    IapWriteByte(EEPROM_ADDR + 3, (unsigned char)(param_b & 0xFF));
}

/*
 * @brief 从 EEPROM 加载 A 和 B
 */
void Load_Params_From_EEPROM() {
    unsigned int a_h, a_l, b_h, b_l;
    a_h = IapReadByte(EEPROM_ADDR + 0);
    a_l = IapReadByte(EEPROM_ADDR + 1);
    b_h = IapReadByte(EEPROM_ADDR + 2);
    b_l = IapReadByte(EEPROM_ADDR + 3);

    // 检查是否为首次烧录 (EEPROM 默认为 0xFF)
    if (a_h == 0xFF && a_l == 0xFF) {
        param_a = 2; // V7: 默认 2s
    } else {
        param_a = (a_h << 8) | a_l;
    }

    if (b_h == 0xFF && b_l == 0xFF) {
        param_b = 15; // V7: 默认 15s
    } else {
        param_b = (b_h << 8) | b_l;
    }
    
    // V7: 数据范围保护 (如果数据无效，重置为默认值)
    if (param_a > 99) { // A 最大 99s
        param_a = 2; // 重置为 2s
    }
    if (param_b > 99) { // B 最大 99s
        param_b = 15; // 重置为 15s
    }
}