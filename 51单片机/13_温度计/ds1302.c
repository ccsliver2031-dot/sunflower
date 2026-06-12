#include "ds1302.h"

// --- 内部工具函数：十进制转BCD码 ---
// 例如: 25 -> 0x25 (二进制 0010 0101)
unsigned char DecToBCD(unsigned char dec)
{
    return (dec / 10 * 16) + (dec % 10);
}

// --- 内部工具函数：BCD码转十进制 ---
// 例如: 0x25 -> 25
unsigned char BCDToDec(unsigned char bcd)
{
    return (bcd / 16 * 10) + (bcd % 16);
}

// --- 底层驱动：写入一个字节 ---
void DS1302_WriteByte(unsigned char command, unsigned char dat)
{
	unsigned char i;
	DS1302_CE = 0;
	DS1302_SCLK = 0;
	DS1302_CE = 1;

    // 发送命令字节
	for(i = 0; i < 8; i++)
	{
		DS1302_IO = command & (0x01 << i);
		DS1302_SCLK = 1; // 上升沿写入
		DS1302_SCLK = 0;
	}
    
    // 发送数据字节
	for(i = 0; i < 8; i++)
	{
		DS1302_IO = dat & (0x01 << i);
		DS1302_SCLK = 1; // 上升沿写入
		DS1302_SCLK = 0;
	}
	DS1302_CE = 0;
}

// --- 底层驱动：读取一个字节 ---
unsigned char DS1302_ReadByte(unsigned char command)
{
	unsigned char i, dat = 0;
	DS1302_CE = 0;
	DS1302_SCLK = 0;
	DS1302_CE = 1;

    // 发送命令字节 (读命令)
	for(i = 0; i < 8; i++)
	{
		DS1302_IO = command & (0x01 << i);
		DS1302_SCLK = 0;
		DS1302_SCLK = 1; // 上升沿写入
		DS1302_SCLK = 0; // 下降沿生效，准备读
	}

    // 读取数据字节
	for(i = 0; i < 8; i++)
	{
		if(DS1302_IO)
			dat |= (0x01 << i);
        // 读数据是在下降沿读取，但为了时序稳定，通常先拉高再拉低，或者保持低电平读取
		DS1302_SCLK = 1;
		DS1302_SCLK = 0; // 下降沿读出下一位
	}
	
	DS1302_CE = 0;
    DS1302_IO = 0; // 释放总线
	return dat;
}

// --- 初始化函数 ---
void DS1302_Init(void)
{
	DS1302_CE = 0;
	DS1302_SCLK = 0;
    // 关闭写保护，允许写入
	DS1302_WriteByte(DS1302_WP, 0x00);
}

// --- 设置时间 (输入为十进制数组) ---
// 数组格式: [0]秒 [1]分 [2]时 [3]日 [4]月 [5]周 [6]年
void DS1302_SetTime(unsigned char *time_buf)
{
	DS1302_WriteByte(DS1302_WP, 0x00); // 关闭写保护
	
	DS1302_WriteByte(DS1302_SEC,  DecToBCD(time_buf[0]));
	DS1302_WriteByte(DS1302_MIN,  DecToBCD(time_buf[1]));
	DS1302_WriteByte(DS1302_HOUR, DecToBCD(time_buf[2]));
	DS1302_WriteByte(DS1302_DATE, DecToBCD(time_buf[3]));
	DS1302_WriteByte(DS1302_MONTH,DecToBCD(time_buf[4]));
	DS1302_WriteByte(DS1302_DAY,  DecToBCD(time_buf[5]));
	DS1302_WriteByte(DS1302_YEAR, DecToBCD(time_buf[6]));
	
	DS1302_WriteByte(DS1302_WP, 0x80); // 打开写保护
}

// --- 读取时间 (输出为十进制数组) ---
// 数组格式: [0]秒 [1]分 [2]时 [3]日 [4]月 [5]周 [6]年
void DS1302_ReadTime(unsigned char *time_buf)
{
	// 注意：读取寄存器地址是 写入地址 | 0x01
	time_buf[0] = BCDToDec(DS1302_ReadByte(DS1302_SEC  | 0x01)); 
	time_buf[1] = BCDToDec(DS1302_ReadByte(DS1302_MIN  | 0x01));
	time_buf[2] = BCDToDec(DS1302_ReadByte(DS1302_HOUR | 0x01));
	time_buf[3] = BCDToDec(DS1302_ReadByte(DS1302_DATE | 0x01));
	time_buf[4] = BCDToDec(DS1302_ReadByte(DS1302_MONTH| 0x01));
	time_buf[5] = BCDToDec(DS1302_ReadByte(DS1302_DAY  | 0x01));
	time_buf[6] = BCDToDec(DS1302_ReadByte(DS1302_YEAR | 0x01));
}