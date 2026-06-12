#include <reg51.h>

sbit LED=P2^0;

typedef unsigned char u8;
typedef unsigned int u16;

void UART_Init()
{
	SCON=0x50;
	TMOD &=0x0F;
	TMOD |=0x20;
	TH1=0xFD;
	TL1=0xFD;
	PCON=0x00;
	TR1=1;
	ES=1;
	EA=1;
}

void SendType(u8 dat)
{
	SBUF=dat;
	while(!TI);
	TI=0;
}

void SendString(char *s)
{
	while(*s!='\0')
	{
		SendType(*s);
		s++;
	}
}


void UART_Routine()interrupt 4
{
	u8 temp;
	if(RI==1)
	{
		RI=0;
		temp=SBUF;
		if(temp=='1'){LED=0;SendString("OPEN");}
		else if(temp=='0'){LED=1;SendString("CLOSE");}
		else if(temp == '\r' || temp == '\n')
        {
        }
		else {SendType(temp); SendString("Error");}
	}
}

void main()
{
	UART_Init();
	while(1){}
}