#include<reg51.h>
unsigned char code seven_seg[] = {0x3F,0x06,0x5B,0x4F,0x66,0x6D,0x7D,0x07, 0x7F, 0x6F};
sbit KEY_1=P3^1;
sbit KEY_2=P3^0;
sbit P2_2=P2^2;
sbit P2_3=P2^3;
sbit P2_4=P2^4;


//数码管显示函数
void seg(unsigned char i,unsigned char j)
{
	i--;
	P2_2=i&0x01;
	P2_3=(i>>1)&0x01;
	P2_4=(i>>2)&0x01;
	P0=seven_seg[j];
}


//延时函数
void delay_ms(unsigned char ms)
{
	unsigned int i,j;
	for (i=ms;i>0;i--)
		for (j=110;j>0;j--);
}


//按键扫描消抖

unsigned char count=0;
void key()
{
	static unsigned char key1_state=0;
	static unsigned char key2_state=0;
	if(KEY_1==0)
	{
		delay_ms(10);
		if(KEY_1==0&&key1_state==0)
		{
			key1_state=1;
			count++;
			if(count>99)count=0;
		}
	}
	else
	{
		key1_state=0;
	}
	if(KEY_2==0)
	{
		delay_ms(10);
		if(KEY_2==0&&key2_state==0)
		{
			key2_state=1;
			if(count>0)
			{
				count--;
			}
		}
	}
	else
	{
		key2_state=0;
	}
	
}

//数码管显示

void seg_show()
{
	unsigned char ge,shi,m;
	unsigned char display[2];
	shi=count/10;
	ge=count%10;
	display[1]=shi;
	display[0]=ge;
	
	for (m=0;m<2;m++)
	{
		P0=0x00;
		seg(m+1,display[m]);
		delay_ms(1);
	}
}

//主函数

void main()
{
		while (1)
		{
			key();
			seg_show();
		}
}
