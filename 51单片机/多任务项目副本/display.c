
#include "main.h"   
#include "config.h" 
#include "display.h"


static unsigned char g_Display_Buffer[3] = {0, 0, 0}; 
static unsigned char g_Display_Dot_Mask = 0; 
static unsigned int g_flash_timer = 0; 

// --- 数码管码表 (共阴极) ---
unsigned char code SegCode[] = { 
    0x3F, 0x06, 0x5B, 0x4F, 0x66, 0x6D, 0x7D, 0x07, 0x7F, 0x6F, // 0-9
    0x77, 0x7C, 0x40 // A, B, -
};


void Display_Set_Buffer(unsigned char buf0, unsigned char buf1, unsigned char buf2, unsigned char dot_mask)
{
    g_Display_Buffer[0] = buf0;
    g_Display_Buffer[1] = buf1;
    g_Display_Buffer[2] = buf2;
    g_Display_Dot_Mask = dot_mask;
}


void Display_Update_FlashTimer(void)
{
    if (SysMode == MODE_SETTINGS) { 
        if (++g_flash_timer >= 600) { 
            g_flash_timer = 0;
        }
    } else {
        g_flash_timer = 0; 
    }
}


void Display_Scan_ISR() {
    static unsigned char scan_index = 0; 
    unsigned char P2_Mask = 0xE3; // 1110 0011
    unsigned char P2_Address = 0x00;
    
    P0 = 0x00; // 关断所有位选 (防鬼影)

    // 闪烁逻辑
    if (SysMode == MODE_SETTINGS && g_flash_timer >= 300) {
        P2 = P2 & P2_Mask; // 熄灭, 确保译码器地址为 000
        return; 
    }

    // 选通点亮 (P2.4=C, P2.3=B, P2.2=A)
    switch(scan_index) {
        case 0: // 显示百位 (Buffer[0]) -> 映射到 Y2 (CBA=010)
            P0 = g_Display_Buffer[0];
            if (g_Display_Dot_Mask & 0x04) P0 |= 0x80; 
            P2_Address = 0x08; // P2.3=1
            break;
        case 1: // 显示十位 (Buffer[1]) -> 映射到 Y1 (CBA=001)
            P0 = g_Display_Buffer[1];
            if (g_Display_Dot_Mask & 0x02) P0 |= 0x80; // (P0.7 = DP)
            P2_Address = 0x04; // P2.2=1
            break;
        case 2: // 显示个位 (Buffer[2]) -> 映射到 Y0 (CBA=000)
            P0 = g_Display_Buffer[2];
            if (g_Display_Dot_Mask & 0x01) P0 |= 0x80; 
            P2_Address = 0x00; // P2.2/3/4 = 0
            break;
    }
    
    P2 = (P2 & P2_Mask) | P2_Address;
    
    if (++scan_index > 2) scan_index = 0;
}