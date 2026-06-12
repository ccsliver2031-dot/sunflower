/**
 * @file    bsp_gpio.h
 * @brief   GPIO 输入输出扫描模块 - 头文件
 *
 * 定义内容：
 *   - X_RAM[10] 数字输入映射（X0-X9）
 *   - Y_RAM[6]  数字输出映射（Y0-Y5）
 *   - GPIO_Scan_Init() / GPIO_Scan() 函数声明
 */
#ifndef __BSP_GPIO_H
#define __BSP_GPIO_H

#include "main.h"

// ==========================================
// GPIO 输入输出扫描
//
// X_RAM[0~9] = 10路数字输入（X0-X9）
// Y_RAM[0~5] = 6路数字输出（Y0-Y5）
//
// 任务0中每1ms调用一次 GPIO_Scan()
// 其他任务直接读写 X_RAM / Y_RAM 即可
// ==========================================

#define X_COUNT  10
#define Y_COUNT  6

extern uint32_t X_RAM[X_COUNT];
extern uint32_t Y_RAM[Y_COUNT];

// 初始化（配置输入输出引脚，CubeMX已配好则可为空）
void GPIO_Scan_Init(void);

// 每1ms调用一次：读取X0-X9，写出Y0-Y5
void GPIO_Scan(void);

#endif /* __BSP_GPIO_H */
