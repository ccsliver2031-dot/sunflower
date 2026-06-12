#include "key.h"
// 必须引入这两个头文件，否则无法调用保存函数
#include "ds1302.h"
#include "eeprom.h"

// 全局变量定义
unsigned char System_Mode = 0;
unsigned char Edit_Index = 0; 
// 时间缓存: 秒 分 时 日 月 周 年
unsigned char Time_Buf[7] = {0x00, 0x00, 0x12, 0x01, 0x01, 0x06, 0x24}; 
int Alarm_Temp_Limit = 250;     // 默认 25.0C
unsigned char Alarm_Clock_H = 10;
unsigned char Alarm_Clock_M = 0;

// 内部静态变量
static unsigned char key_mode_cnt = 0;
static bit key_mode_pressed = 0;

void Key_Init(void)
{
    KEY_MODE = 1;
    KEY_ADD = 1;
    KEY_DEC = 1;
}

// 辅助函数：限制数值范围
void Modify_Value(unsigned char *val, char change, unsigned char max)
{
    if (change > 0) {
        if (*val >= max) *val = 0;
        else (*val)++;
    } else {
        if (*val == 0) *val = max;
        else (*val)--;
    }
}

// 核心按键扫描函数
void Key_Scan(void)
{
    // ================== K1 (模式/切换) ==================
    if (KEY_MODE == 0) 
    {
        key_mode_cnt++;
        if (key_mode_cnt > 100) // 长按 > 2秒
        {
            key_mode_cnt = 0;
            key_mode_pressed = 1; 
            
            // 切换模式
            System_Mode++;
            if (System_Mode > MODE_SET_CLOCK) System_Mode = MODE_NORMAL;
            
            Edit_Index = 0; // 重置光标
            
            // --- 核心修复：退出设置模式时自动保存 ---
            if(System_Mode == MODE_NORMAL) 
            {
                DS1302_SetTime(Time_Buf); // 写入时间到 RTC 芯片
                System_Save_Settings();   // 写入设置到 EEPROM 芯片
            }
        }
    }
    else // 按键抬起
    {
        if (key_mode_cnt > 2 && !key_mode_pressed) // 短按
        {
            // 模式1(设时间): 切换光标
            if (System_Mode == MODE_SET_TIME) 
            {
                Edit_Index++;
                if (Edit_Index > 5) Edit_Index = 0; 
            }
            // 模式3(设闹钟): 切换时/分
            if (System_Mode == MODE_SET_CLOCK)
            {
                if(Edit_Index == 0) Edit_Index = 1;
                else Edit_Index = 0;
            }
        }
        key_mode_cnt = 0;
        key_mode_pressed = 0;
    }

    // ================== K2 (加) ==================
    if (KEY_ADD == 0)
    {
        switch(System_Mode)
        {
            case MODE_SET_TIME:
                if(Edit_Index == 0) Modify_Value(&Time_Buf[6], 1, 99); // 年
                if(Edit_Index == 1) Modify_Value(&Time_Buf[4], 1, 12); // 月
                if(Edit_Index == 2) Modify_Value(&Time_Buf[3], 1, 31); // 日
                if(Edit_Index == 3) Modify_Value(&Time_Buf[2], 1, 23); // 时
                if(Edit_Index == 4) Modify_Value(&Time_Buf[1], 1, 59); // 分
                if(Edit_Index == 5) Modify_Value(&Time_Buf[0], 1, 59); // 秒
                break;

            case MODE_SET_TEMP:
                Alarm_Temp_Limit += 5; // +0.5度
                if(Alarm_Temp_Limit > 990) Alarm_Temp_Limit = 990;
                break;

            case MODE_SET_CLOCK:
                if(Edit_Index == 0) Modify_Value(&Alarm_Clock_H, 1, 23);
                else Modify_Value(&Alarm_Clock_M, 1, 59);
                break;
        }
    }

    // ================== K3 (减) ==================
    if (KEY_DEC == 0)
    {
        switch(System_Mode)
        {
            case MODE_SET_TIME:
                if(Edit_Index == 0) Modify_Value(&Time_Buf[6], -1, 99);
                if(Edit_Index == 1) Modify_Value(&Time_Buf[4], -1, 12);
                if(Edit_Index == 2) Modify_Value(&Time_Buf[3], -1, 31);
                if(Edit_Index == 3) Modify_Value(&Time_Buf[2], -1, 23);
                if(Edit_Index == 4) Modify_Value(&Time_Buf[1], -1, 59);
                if(Edit_Index == 5) Modify_Value(&Time_Buf[0], -1, 59);
                break;

            case MODE_SET_TEMP:
                Alarm_Temp_Limit -= 5;
                if(Alarm_Temp_Limit < 0) Alarm_Temp_Limit = 0;
                break;

            case MODE_SET_CLOCK:
                if(Edit_Index == 0) Modify_Value(&Alarm_Clock_H, -1, 23);
                else Modify_Value(&Alarm_Clock_M, -1, 59);
                break;
        }
    }
}