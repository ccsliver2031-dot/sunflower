#include "os_cfg.h" 
#include "eeprom.h"

// --- 硬件引脚定义 ---
sbit IIC_SCL=P2^1; // SCL时钟线
sbit IIC_SDA=P2^0; // SDA数据线

// --- EEPROM 定义 ---
#define EEPROM_ADDR 0x04 
#define AT24C02_WRITE_ADDR 0xA0 
#define AT24C02_READ_ADDR 0xA1 

/* ==================================================================== */
/* --- AT24C02 I2C 驱动 --- */
/* ==================================================================== */

static void IIC_Delay(void) { 
    _nop_(); _nop_(); _nop_(); _nop_(); _nop_();
}

static void IIC_Write_Delay_ms(unsigned char ms) { 
    unsigned char i, j;
    while(ms--) {
        i = 12; j = 168;
        do { while (--j); } while (--i);
    }
}

static void IIC_Start(void) {
    IIC_SCL = 1; IIC_SDA = 1; IIC_Delay();
    IIC_SDA = 0; IIC_Delay();
    IIC_SCL = 0; IIC_Delay();
}

static void IIC_Stop(void) {
    IIC_SCL = 0; IIC_SDA = 0; IIC_Delay();
    IIC_SCL = 1; IIC_Delay();
    IIC_SDA = 1; IIC_Delay();
}

static bit IIC_Wait_Ack(void) {
    unsigned char retry = 200;
    IIC_SDA = 1; IIC_Delay();
    IIC_SCL = 1; IIC_Delay();
    while(IIC_SDA) { 
        if (--retry == 0) {
            IIC_Stop();
            return 1; // NACK
        }
    }
    IIC_SCL = 0; IIC_Delay();
    return 0; // ACK
}

static void IIC_Write_Byte(unsigned char dat) {
    unsigned char i;
    for (i = 0; i < 8; i++) {
        IIC_SCL = 0; IIC_Delay();
        if (dat & 0x80) IIC_SDA = 1;
        else IIC_SDA = 0;
        dat <<= 1;
        IIC_Delay();
        IIC_SCL = 1; IIC_Delay();
    }
    IIC_SCL = 0;
}

static unsigned char IIC_Read_Byte(bit ack) {
    unsigned char i, dat = 0;
    IIC_SDA = 1; 
    for (i = 0; i < 8; i++) {
        dat <<= 1;
        IIC_SCL = 0; IIC_Delay();
        IIC_SCL = 1; IIC_Delay();
        if (IIC_SDA) dat |= 0x01;
    }
    IIC_SCL = 0; IIC_Delay();
    if (ack) IIC_SDA = 0; // ACK
    else IIC_SDA = 1; // NACK
    IIC_Delay();
    IIC_SCL = 1; IIC_Delay();
    IIC_SCL = 0;
    return dat;
}

static unsigned char AT24C02_ReadByte(unsigned char word_addr) {
    unsigned char dat;
    EA = 0; 
    IIC_Start();
    IIC_Write_Byte(AT24C02_WRITE_ADDR);
    if(IIC_Wait_Ack()) { EA=1; return 0xFF; } 
    IIC_Write_Byte(word_addr);
    if(IIC_Wait_Ack()) { EA=1; return 0xFF; }
    IIC_Start(); 
    IIC_Write_Byte(AT24C02_READ_ADDR);
    if(IIC_Wait_Ack()) { EA=1; return 0xFF; }
    dat = IIC_Read_Byte(0); 
    IIC_Stop();
    EA = 1; 
    return dat;
}

static void AT24C02_WriteByte(unsigned char word_addr, unsigned char dat) {
    EA = 0; 
    IIC_Start();
    IIC_Write_Byte(AT24C02_WRITE_ADDR);
    if(IIC_Wait_Ack()) { EA=1; return; } 
    IIC_Write_Byte(word_addr);
    if(IIC_Wait_Ack()) { EA=1; return; }
    IIC_Write_Byte(dat);
    if(IIC_Wait_Ack()) { EA=1; return; }
    IIC_Stop();
    IIC_Write_Delay_ms(5); 
    EA = 1; 
}

// --- 公开的接口函数 ---

void EEPROM_SaveParams(unsigned int a, unsigned int b) {
    AT24C02_WriteByte(EEPROM_ADDR + 0, (unsigned char)(a >> 8));
    AT24C02_WriteByte(EEPROM_ADDR + 1, (unsigned char)(a & 0xFF));
    AT24C02_WriteByte(EEPROM_ADDR + 2, (unsigned char)(b >> 8));
    AT24C02_WriteByte(EEPROM_ADDR + 3, (unsigned char)(b & 0xFF));
}

void EEPROM_LoadParams(unsigned int *a, unsigned int *b) {
    unsigned int a_h, a_l, b_h, b_l;
    a_h = AT24C02_ReadByte(EEPROM_ADDR + 0);
    a_l = AT24C02_ReadByte(EEPROM_ADDR + 1);
    b_h = AT24C02_ReadByte(EEPROM_ADDR + 2);
    b_l = AT24C02_ReadByte(EEPROM_ADDR + 3);

    if (a_h == 0xFF && a_l == 0xFF) { *a = 2; } 
    else { *a = (a_h << 8) | a_l; }

    if (b_h == 0xFF && b_l == 0xFF) { *b = 15; } 
    else { *b = (b_h << 8) | b_l; }
    
    if (*a > 99) { *a = 2; }
    if (*b > 99) { *b = 15; }
}