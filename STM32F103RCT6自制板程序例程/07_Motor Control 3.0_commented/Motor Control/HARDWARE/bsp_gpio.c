/**
 * @file    bsp_gpio.c
 * @brief   GPIO 输入输出扫描模块
 *
 * 核心功能：
 *   - 10 路数字输入 X0-X9（当前使用 X0-X4 = PC0~PC4）
 *   - 6 路数字输出 Y0-Y5（当前使用 Y0-Y3 = PB12~PB15）
 *   - 每 1ms 由 task0 调用 GPIO_Scan()，刷新 X_RAM / Y_RAM
 *
 * 使用方式：其他任务直接读写 X_RAM[] / Y_RAM[] 即可
 *   例：if (X_RAM[0]) Y_RAM[1] = 1;  // X0 高电平时点亮 Y1
 */
#include "bsp_gpio.h"
#include "bsp_hw.h"

// ==========================================
// 全局变量（清单要求）
// 其他任务直接读写这两个数组即可
// ==========================================
uint32_t X_RAM[X_COUNT] = {0};   // 输入：X0-X9
uint32_t Y_RAM[Y_COUNT] = {0};   // 输出：Y0-Y5

// ==========================================
// 引脚映射表（根据实际硬件修改）
//
// 当前硬件：
//   输入 X0-X4 = PC0 ~ PC4
//   输出 Y0-Y3 = PB12 ~ PB15
// ==========================================
typedef struct {
    GPIO_TypeDef *port;
    uint16_t      pin;
} GPIO_Map_t;

// --- 输入引脚 X0-X4 ---
static const GPIO_Map_t X_Pins[X_COUNT] = {
    { GPIOC, GPIO_PIN_0 },   // X0 = PC0
    { GPIOC, GPIO_PIN_1 },   // X1 = PC1
    { GPIOC, GPIO_PIN_2 },   // X2 = PC2
    { GPIOC, GPIO_PIN_3 },   // X3 = PC3
    { GPIOC, GPIO_PIN_4 },   // X4 = PC4
    { NULL,  0 },             // X5 未使用
    { NULL,  0 },             // X6 未使用
    { NULL,  0 },             // X7 未使用
		
    { NULL,  0 },             // X8 未使用
    { NULL,  0 },             // X9 未使用
};

// --- 输出引脚 Y0-Y3 ---
static const GPIO_Map_t Y_Pins[Y_COUNT] = {
    { GPIOB, GPIO_PIN_12 },  // Y0 = PB12
    { GPIOB, GPIO_PIN_13 },  // Y1 = PB13
    { GPIOB, GPIO_PIN_14 },  // Y2 = PB14
    { GPIOB, GPIO_PIN_15 },  // Y3 = PB15
    { NULL,  0 },             // Y4 未使用
    { NULL,  0 },             // Y5 未使用
};

// ==========================================
// 初始化
// ==========================================
void GPIO_Scan_Init(void)
{
    // CubeMX 已配置 PC0-4 为输入，PB12-15 为输出
    // 运行时初始化 X_RAM/Y_RAM
    for (uint8_t i = 0; i < X_COUNT; i++)
        X_RAM[i] = 0;
    for (uint8_t i = 0; i < Y_COUNT; i++)
        Y_RAM[i] = 0;
}

// ==========================================
// GPIO 扫描（每1ms调用一次）
//
// 读取 X0-X4 → X_RAM[0~4]
// Y_RAM[0~3] → 写出 Y0-Y3
// ==========================================
void GPIO_Scan(void)
{
    uint8_t i;

    // 读取输入：X0-X4 → X_RAM[]
    for (i = 0; i < X_COUNT; i++)
    {
        if (X_Pins[i].port == NULL) continue;  // 跳过未使用的引脚
        X_RAM[i] = HW_GPIO_Read(X_Pins[i].port, X_Pins[i].pin);
    }

    // 写出输出：Y_RAM[] → Y0-Y3
    for (i = 0; i < Y_COUNT; i++)
    {
        if (Y_Pins[i].port == NULL) continue;  // 跳过未使用的引脚
        HW_GPIO_Write(Y_Pins[i].port, Y_Pins[i].pin, Y_RAM[i] ? HW_GPIO_HIGH : HW_GPIO_LOW);
    }
}
