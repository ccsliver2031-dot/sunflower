#ifndef __DISPLAY_H__
#define __DISPLAY_H__

// --- 公开给 main.c 调用的接口 ---
void Display_Set_Buffer(unsigned char buf0, unsigned char buf1, unsigned char buf2, unsigned char dot_mask);

// --- 公开给 timer.c 调用的接口 ---
void Display_Scan_ISR(void);
void Display_Update_FlashTimer(void);

// --- 码表定义 (公开给 main.c 使用) ---
#define SEG_A (10)
#define SEG_B (11)
#define SEG_DASH (12)

extern unsigned char code SegCode[];

#endif