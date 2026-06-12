#include "ap3216c.h"
#include "myiic.h"
#include <rtthread.h>
#include "board.h"
#include <stdint.h>

/* 1. ???????????????? */
typedef uint8_t  u8;
typedef uint16_t u16;
typedef uint32_t u32;

/* 2. ????????,????? RT-Thread ??????? */
#define delay_ms(x) rt_thread_mdelay(x)



/*********************************************************************************
			  ___   _     _____  _____  _   _  _____  _____  _   __
			 / _ \ | |   |_   _||  ___|| \ | ||_   _||  ___|| | / /
			/ /_\ \| |     | |  | |__  |  \| |  | |  | |__  | |/ /
			|  _  || |     | |  |  __| | . ` |  | |  |  __| |    \
			| | | || |_____| |_ | |___ | |\  |  | |  | |___ | |\  \
			\_| |_/\_____/\___/ \____/ \_| \_/  \_/  \____/ \_| \_/

 *	******************************************************************************
 *	本程序只供学习使用，未经作者许可，不得用于其它任何用途
 *	ALIENTEK Pandora STM32L475 IOT开发板
 *	AP3216C驱动代码
 *	正点原子@ALIENTEK
 *	技术论坛:www.openedv.com
 *	创建日期:2018/10/27
 *	版本：V1.0
 *	版权所有，盗版必究。
 *	Copyright(C) 广州市星翼电子科技有限公司 2014-2024
 *	All rights reserved
 *	******************************************************************************
 *	初始版本
 *	******************************************************************************/

/**
 * @brief	初始化AP3216C
 *
 * @param   void
 *
 * @return  u8		0,初始化成功
 *					1,初始化失败
 */
u8 AP3216C_Init(void)
{
    u8 temp = 0;
    IIC_Init();         				//初始化IIC
    AP3216C_WriteOneByte(0x00, 0X04);	//复位AP3216C
    delay_ms(50);						//AP33216C复位至少10ms
    AP3216C_WriteOneByte(0x00, 0X03);	//开启ALS、PS+IR
    temp = AP3216C_ReadOneByte(0X00);		//读取刚刚写进去的0X03

    if(temp == 0X03)return 0;				//AP3216C正常

    else return 1;						//AP3216C失败
}

/**
 * @brief	读取AP3216C的数据,读取原始数据，包括ALS,PS和IR
 *			注意！如果同时打开ALS,IR+PS的话两次数据读取的时间间隔要大于112.5ms
 *
 * @param   ir	红外数据
 * @param   ps	距离数据
 * @param   als	光敏数据
 *
 * @return  void
 */
void AP3216C_ReadData(u16* ir, u16* ps, u16* als)
{
    u8 buf[6];
    u8 i;

    for(i = 0; i < 6; i++)
    {
        buf[i] = AP3216C_ReadOneByte(0X0A + i);		//循环读取所有传感器数据
    }

    if(buf[0] & 0X80)*ir = 0;						//IR_OF位为1,则数据无效

    else *ir = ((u16)buf[1] << 2) | (buf[0] & 0X03); 	//读取IR传感器的数据

    *als = ((u16)buf[3] << 8) | buf[2];				//读取ALS传感器的数据

    if(buf[4] & 0x40)*ps = 0;    					//IR_OF位为1,则数据无效

    else *ps = ((u16)(buf[5] & 0X3F) << 4) | (buf[4] & 0X0F); //读取PS传感器的数据
}

/**
 * @brief	IIC写一个字节
 *
 * @param   reg		寄存器地址
 * @param   data	要写入的数据
 *
 * @return  u8		0,正常,其他,错误代码
 */
u8 AP3216C_WriteOneByte(u8 reg, u8 data)
{
    IIC_Start();
    IIC_Send_Byte(AP3216C_ADDR | 0X00); //发送器件地址+写命令

    if(IIC_Wait_Ack())          //等待应答
    {
        IIC_Stop();
        return 1;
    }

    IIC_Send_Byte(reg);         //写寄存器地址
    IIC_Wait_Ack();             //等待应答
    IIC_Send_Byte(data);        //发送数据

    if(IIC_Wait_Ack())          //等待ACK
    {
        IIC_Stop();
        return 1;
    }

    IIC_Stop();
    return 0;
}

/**
 * @brief	IIC读一个字节
 *
 * @param   reg		寄存器地址
 *
 * @return  u8		读到的数据
 */
u8 AP3216C_ReadOneByte(u8 reg)
{
    u8 res;
    IIC_Start();
    IIC_Send_Byte(AP3216C_ADDR | 0X00); //发送器件地址+写命令
    IIC_Wait_Ack();             //等待应答
    IIC_Send_Byte(reg);         //写寄存器地址
    IIC_Wait_Ack();             //等待应答
    IIC_Start();
    IIC_Send_Byte(AP3216C_ADDR | 0X01); //发送器件地址+读命令
    IIC_Wait_Ack();             //等待应答
    res = IIC_Read_Byte(0);		//读数据,发送nACK
    IIC_Stop();                 //产生一个停止条件
    return res;
}

