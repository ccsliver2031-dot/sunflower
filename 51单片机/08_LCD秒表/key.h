#ifndef __KEY_H__
#define __KEY_H__

// 状态定义
#define MODE_IDLE 0
#define MODE_RUN  1
#define MODE_STOP 2

// 全局变量声明 (extern)
extern unsigned char SYSMODE;       // 系统模式
extern unsigned int counting;       // 计数值 (0.1秒为单位)
extern bit is_counting;             // 是否正在计数标志

extern volatile bit K1_Short_Flag;  // 按键标志
extern volatile bit K2_Short_Flag;

// 函数声明
void Key_Scan_Task(void); // 按键扫描
void Logic_Update(void);  // 业务逻辑判断

#endif