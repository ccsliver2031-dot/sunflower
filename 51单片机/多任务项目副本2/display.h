#ifndef __DISPLAY_H
#define __DISPLAY_H

void Display_Set_Buffer(unsigned char buf0, unsigned char buf1, unsigned char buf2, unsigned char dot_mask);
void Display_Update_FlashTimer(void);
void Display_Scan_Task(void);

#endif