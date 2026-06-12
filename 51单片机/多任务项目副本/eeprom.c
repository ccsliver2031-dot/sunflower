/*******************************************************************************
 * 文件名： eeprom.c
 * 描述：   外部 EEPROM (AT24C02) 参数存储驱动
 * (基于 24c02.c 和 iic.c)
 *******************************************************************************/
#include "config.h" // 包含硬件定义和 EEPROM_ADDR
#include "24c02.h"  // 包含 AT24C02 驱动函数

// 假设 EEPROM_ADDR 在 config.h 中定义 (例如 #define EEPROM_ADDR 0x00)
// AT24C02 的地址范围是 0x00 - 0xFF (256 字节)

// --- (公开) 保存参数 ---
/**
 * @brief 保存两个 unsigned int 参数到外部 EEPROM
 * @param a 第一个参数
 * @param b 第二个参数
 */
void EEPROM_SaveParams(unsigned int a, unsigned int b) {
    // AT24C02 是按字节写入的，不需要像 IAP 那样先擦除扇区
    // at24c02_write_one_byte 函数内部已包含写周期延时
    
    // 写入参数 a (高8位, 低8位)
    at24c02_write_one_byte(EEPROM_ADDR + 0, (unsigned char)(a >> 8));
    at24c02_write_one_byte(EEPROM_ADDR + 1, (unsigned char)(a & 0xFF));
    
    // 写入参数 b (高8位, 低8位)
    at24c02_write_one_byte(EEPROM_ADDR + 2, (unsigned char)(b >> 8));
    at24c02_write_one_byte(EEPROM_ADDR + 3, (unsigned char)(b & 0xFF));
}

// --- (公开) 加载参数 ---
/**
 * @brief 从外部 EEPROM 加载两个 unsigned int 参数
 * @param a 指向第一个参数的指针 (用于返回值)
 * @param b 指向第二个参数的指针 (用于返回值)
 */
void EEPROM_LoadParams(unsigned int *a, unsigned int *b) {
    unsigned int a_h, a_l, b_h, b_l;

    // 从 EEPROM 读取4个字节
    a_h = at24c02_read_one_byte(EEPROM_ADDR + 0);
    a_l = at24c02_read_one_byte(EEPROM_ADDR + 1);
    b_h = at24c02_read_one_byte(EEPROM_ADDR + 2);
    b_l = at24c02_read_one_byte(EEPROM_ADDR + 3);

    // --- 以下逻辑与你的原始 IAP 版本完全相同 ---

    // 检查是否为首次烧录 (EEPROM 默认为 0xFF)
    if (a_h == 0xFF && a_l == 0xFF) {
        *a = 2; // 默认 2s
    } else {
        *a = (a_h << 8) | a_l;
    }

    if (b_h == 0xFF && b_l == 0xFF) {
        *b = 15; // 默认 15s
    } else {
        *b = (b_h << 8) | b_l;
    }
    
    // 数据范围保护 (如果数据无效，重置为默认值)
    if (*a > 99) { *a = 2; }
    if (*b > 99) { *b = 15; }
}