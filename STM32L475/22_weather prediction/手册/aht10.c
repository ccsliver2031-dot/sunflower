#include "aht10.h"
#include <rtthread.h>
#include <rtdevice.h>
#include "board.h"

#define AHT_SCL_PIN GET_PIN(D, 6)
#define AHT_SDA_PIN GET_PIN(C, 1)

static void aht_delay(void) {
    uint32_t i = 150; while(i--); 
}

/* ?? ????:??????????,???????????? */
static void SDA_IN(void) { rt_pin_mode(AHT_SDA_PIN, PIN_MODE_INPUT); }
static void SDA_OUT(void) { rt_pin_mode(AHT_SDA_PIN, PIN_MODE_OUTPUT); }

static void AHT_IIC_Init(void) {
    rt_pin_mode(AHT_SCL_PIN, PIN_MODE_OUTPUT);
    SDA_OUT();
    rt_pin_write(AHT_SCL_PIN, PIN_HIGH);
    rt_pin_write(AHT_SDA_PIN, PIN_HIGH);
}

static void AHT_IIC_Start(void) {
    SDA_OUT();
    rt_pin_write(AHT_SDA_PIN, PIN_HIGH);
    rt_pin_write(AHT_SCL_PIN, PIN_HIGH);
    aht_delay();
    rt_pin_write(AHT_SDA_PIN, PIN_LOW);
    aht_delay();
    rt_pin_write(AHT_SCL_PIN, PIN_LOW);
}

static void AHT_IIC_Stop(void) {
    SDA_OUT();
    rt_pin_write(AHT_SCL_PIN, PIN_LOW);
    rt_pin_write(AHT_SDA_PIN, PIN_LOW);
    aht_delay();
    rt_pin_write(AHT_SCL_PIN, PIN_HIGH);
    aht_delay();
    rt_pin_write(AHT_SDA_PIN, PIN_HIGH);
    aht_delay();
}

static u8 AHT_IIC_Wait_Ack(void) {
    u8 ack = 0;
    SDA_OUT();
    rt_pin_write(AHT_SDA_PIN, PIN_HIGH); 
    aht_delay();
    
    SDA_IN(); /* ?? ?????,????????! */
    rt_pin_write(AHT_SCL_PIN, PIN_HIGH);
    aht_delay();
    ack = rt_pin_read(AHT_SDA_PIN); 
    rt_pin_write(AHT_SCL_PIN, PIN_LOW);
    return ack;
}

static void AHT_IIC_Send_Byte(u8 txd) {
    SDA_OUT();
    for(u8 i = 0; i < 8; i++) {
        rt_pin_write(AHT_SDA_PIN, (txd & 0x80) ? PIN_HIGH : PIN_LOW);
        txd <<= 1;
        aht_delay();
        rt_pin_write(AHT_SCL_PIN, PIN_HIGH);
        aht_delay();
        rt_pin_write(AHT_SCL_PIN, PIN_LOW);
        aht_delay();
    }
}

static u8 AHT_IIC_Read_Byte(u8 ack) {
    u8 receive = 0;
    
    // ?? 1. ??:?????? SDA ?
    SDA_IN(); 
    
    for(u8 i = 0; i < 8; i++) {
        rt_pin_write(AHT_SCL_PIN, PIN_LOW);
        aht_delay(); // ????????
        
        rt_pin_write(AHT_SCL_PIN, PIN_HIGH);
        aht_delay(); // ?? ??? SCL ?????,?????????
        
        receive <<= 1;
        if(rt_pin_read(AHT_SDA_PIN)) receive++;
        
        rt_pin_write(AHT_SCL_PIN, PIN_LOW); // ?????
        aht_delay();
    }

    // ?? 2. ?? 8 ??,?????????? ACK/NACK
    SDA_OUT(); 
    if (!ack) rt_pin_write(AHT_SDA_PIN, PIN_HIGH); // NACK
    else rt_pin_write(AHT_SDA_PIN, PIN_LOW);       // ACK
    
    aht_delay();
    rt_pin_write(AHT_SCL_PIN, PIN_HIGH);
    aht_delay(); // ??????
    rt_pin_write(AHT_SCL_PIN, PIN_LOW);
    
    return receive;
}

u8 AHT10_Write_Data(u8 cmd, u8 *data, u8 len) {
    AHT_IIC_Start();
    AHT_IIC_Send_Byte((0x38 << 1) | 0); 
    if(AHT_IIC_Wait_Ack()) { AHT_IIC_Stop(); return 1; }
    AHT_IIC_Send_Byte(cmd);
    AHT_IIC_Wait_Ack();
    for(u8 i = 0; i < len; i++) {
        AHT_IIC_Send_Byte(data[i]);
        AHT_IIC_Wait_Ack();
    }
    AHT_IIC_Stop();
    return 0;
}

u8 AHT10_Read_Data(u8 *data, u8 len) {
    AHT_IIC_Start();
    AHT_IIC_Send_Byte((0x38 << 1) | 0x01); 
    if(AHT_IIC_Wait_Ack()) { AHT_IIC_Stop(); return 1; }
    for(u8 i = 0; i < len; i++) {
        if(i == (len - 1)) data[i] = AHT_IIC_Read_Byte(0); 
        else data[i] = AHT_IIC_Read_Byte(1); 
    }
    AHT_IIC_Stop();
    return 0;
}

u8 AHT10_Init(void) {
    u8 temp[2] = {0, 0};
    u8 status = 0;

    AHT_IIC_Init(); 
    rt_thread_mdelay(50); 

    temp[0] = 0x00; temp[1] = 0x00;
    AHT10_Write_Data(0xA8, temp, 2);
    rt_thread_mdelay(20);

    temp[0] = 0x08; temp[1] = 0x00;
    AHT10_Write_Data(0xE1, temp, 2);
    rt_thread_mdelay(200);

    AHT_IIC_Start();
    AHT_IIC_Send_Byte((0x38 << 1) | 0x01);
    if(AHT_IIC_Wait_Ack() == 0) status = AHT_IIC_Read_Byte(0);
    AHT_IIC_Stop();

    rt_kprintf("AHT10 Init Status: %02X\n", status);
    if ((status & 0x08) == 0) return 1; 
    return 0; 
}

void AHT10_Read_TempHum(float *temp, float *humi) {
    u8 cmd[2] = {0x33, 0x00}; // ???? 0x33 ???
    u8 data[6] = {0};
    
    *temp = -99.9; *humi = -99.9;

    if (AHT10_Write_Data(0xAC, cmd, 2) != 0) return;

    rt_thread_mdelay(100);

    if (AHT10_Read_Data(data, 6) != 0) return;

    uint32_t h = ((uint32_t)data[1] << 12) | ((uint32_t)data[2] << 4) | (data[3] >> 4);
    *humi = (h * 100.0) / 1048576.0;

    uint32_t t = ((uint32_t)(data[3] & 0x0F) << 16) | ((uint32_t)data[4] << 8) | data[5];
    *temp = (t * 200.0) / 1048576.0 - 50.0;
}