#include<reg51.h>
sbit key1=P3^1;
sbit LED=P2^0;


void delay_ms(unsigned int x)
{
	unsigned int i,j;
	for (i=0;i<x;i++)
		for (j=0;j<120;j++);
}

void key()
{
	if(key1==0)
	{
		delay_ms(50);
		if(key1==0)
		{
			while(key1==0);
			LED=!LED;
		}
	}
}	

void main()
{
	P0=0x00;
	while(1)
	{
		key();
	}
		
}