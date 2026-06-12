#include "os_cfg.h"
#include "display.h"

#define MODE_SETTINGS 1 

// --- 依赖的全局变量 ---
extern unsigned char SysMode;

// --- 模块内部变量 ---
static unsigned char g_Display_Buffer[3] = {0, 0, 0};
static unsigned char g_Display_Dot_Mask = 0;
static unsigned int g_flash_timer = 0;

static unsigned char code SegCode[] = { 
    0x3F, 0x06, 0x5B, 0x4F, 0x66, 0x6D, 0x7D, 0x07, 0x7F, 0x6F, // 0-9
    0x77, 0x7C, 0x40 // A, B, -
};

// --- 公开的函数 ---

void Display_Set_Buffer(unsigned char buf0, unsigned char buf1, unsigned char buf2, unsigned char dot_mask) {
    g_Display_Buffer[0] = SegCode[buf0];
    g_Display_Buffer[1] = SegCode[buf1];
    g_Display_Buffer[2] = SegCode[buf2];
    g_Display_Dot_Mask = dot_mask;
}

void Display_Update_FlashTimer(void) {
    if (SysMode == MODE_SETTINGS) { 
        if (++g_flash_timer >= 600) { g_flash_timer = 0; }
    } else { g_flash_timer = 0; }
}

void Display_Scan_Task() { 
    static unsigned char scan_index = 0; 
    unsigned char P2_Mask = 0xE3; // 1110 0011
    unsigned char P2_Address = 0x00;
    unsigned char P0_Data = 0x00; 

    if (SysMode == MODE_SETTINGS && g_flash_timer >= 300) {
        P0 = 0x00; 
        P2 = P2 & P2_Mask; 
        if (++scan_index > 2) scan_index = 0;
        return; 
    }

    switch(scan_index) {
        case 0: // 百位
            P2_Address = 0x08; 
            P0_Data = g_Display_Buffer[0];
            if (g_Display_Dot_Mask & 0x04) P0_Data |= 0x80; 
            break;
        case 1: // 十位
            P2_Address = 0x04; 
            P0_Data = g_Display_Buffer[1];
            if (g_Display_Dot_Mask & 0x02) P0_Data |= 0x80;
            break;
        case 2: // 个位
            P2_Address = 0x00; 
            P0_Data = g_Display_Buffer[2];
            if (g_Display_Dot_Mask & 0x01) P0_Data |= 0x80; 
            break;
    }
    
    // 无鬼影时序
    P0 = 0x00; 
    P2 = (P2 & P2_Mask) | P2_Address; 
    P0 = P0_Data; 
    
    if (++scan_index > 2) scan_index = 0;
}