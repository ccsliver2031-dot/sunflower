#include<reg51.h>
code unsigned char seven_seg[]={0x3F,0x06,0x5B,0x4F,0x66,0x6D,0x7D,0x07, 0x7F, 0x6F};
sbit P2_2=P2^2;
sbit P2_3=P2^3;
sbit P2_4=P2^4;

#define DP_CODE 0x80

void seg(unsigned char i, unsigned char j)
{
		unsigned char segment_data;
		segment_data=seven_seg[j];
	  segment_data=segment_data|DP_CODE;
    i--;
    P2_2 = i & 0x01;          // bit0 ¡ú A (P2.2)
    P2_3 = (i>>1)&0x01;   // bit1 ¡ú B (P2.3)
    P2_4 = (i>>2)&0x01;   // bit2 ¡ú C (P2.4)
    P0 = segment_data;
}


unsigned char cp,n,ge,shi;
unsigned char display[2];
static unsigned char m;
void timer0_isr()interrupt 1
{
	TL0=(65536-5000)%256;
	TH0=(65536-5000)/256;
	cp++;
	if(cp>200)
	{
		n++;
		cp=0;
		if(n>=100)n=0;
		ge=n%10;
		shi=n/10;
		display[0]=ge;
		display[1]=shi;
	}
	P0=0x00;
	seg(m+1,display[m]);
	m++;
	if(m>=2)m=0;	
	
	}

void timer0_init()
{
	TMOD=0x01;
	TL0=(65536-5000)%256;
	TH0=(65536-5000)/256;
	EA=1;
	ET0=1;
	TR0=1;
	
}

void main()
{
	timer0_init();
	while(1);
}