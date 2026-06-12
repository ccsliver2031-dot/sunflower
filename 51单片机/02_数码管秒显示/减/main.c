#include<reg51.h>

// 七段码定义：0-9 (共阴极)
code unsigned char seven_seg[]={0x3F,0x06,0x5B,0x4F,0x66,0x6D,0x7D,0x07, 0x7F, 0x6F};

// 小数点的七段码 (假设P0.7是DP，共阴极)
#define DP_CODE 0x80

sbit P2_2=P2^2;
sbit P2_3=P2^3;
sbit P2_4=P2^4;

// seg函数：直接输出传入的七段码
void seg(unsigned char i, unsigned char data_out)
{
    i--;
    P2_2 = i & 0x01; // bit0
    P2_3 = (i>>1)&0x01;// bit1
    P2_4 = (i>>2)&0x01;// bit2
    P0 = data_out;
}

// n 用来存储 10 * 实际值 (50 = 5.0, 99 = 9.9)
unsigned char n; 

// 【关键修改 1】
// 倒计时运行标志位
bit countdown_running = 0; // 默认停止

// 【关键修改 2】
// n_x() 用于设置倒计时的起始秒数
void n_x(unsigned char x)
{
    // x 是秒数 (例如 5)
    // n 存储 10 * x (例如 50)
	n = x * 10; 
    
    // 如果 n>0，则启动倒计时
    if (n > 0)
    {
        countdown_running = 1;
    }
    else
    {
        countdown_running = 0;
    }
}

unsigned char cp;
unsigned char ten, unit, decimal, integer_part; 

// seg_data[1] 是左边的数码管, seg_data[0] 是右边的数码管
unsigned char seg_data[2]; 
static unsigned char m;

void timer0_isr()interrupt 1
{
	TL0=(65536-5000)%256;
	TH0=(65536-5000)/256;
	cp++;
	
    // 0.1 秒 (100ms) 更新一次
	if(cp > 20) 
	{
		cp = 0; // 重置计数器
        
        // 【关键修改 3】
        // 只有在 "运行" 标志位置位时才执行倒计时
        if (countdown_running)
        {
            if (n > 0)
            {
                n--; // n 递减
            }
            
            if (n == 0) // 如果 n 减到了 0
            {
                countdown_running = 0; // 停止倒计时
            }
        }
        
        // ------------------ 显示计算逻辑 ------------------
        // (此逻辑在 cp>20 时总会运行，确保 n=0 时也能刷新显示 0.0)
        
        decimal = n % 10;
        integer_part = n / 10;
        unit = integer_part % 10;
        ten  = integer_part / 10;
        
        // ------------------ 七段码赋值逻辑 ------------------
        
        if (n >= 100)
        {
            // 处理 10.0 或更高 (例如 n_x(15) -> 15.0)
            // n=100 (10.0) 显示 "10" (无小数点)
            seg_data[1] = seven_seg[ten];  // 左 = 1
            seg_data[0] = seven_seg[unit]; // 右 = 0
        }
        else
        {
            // n=99 (9.9) 到 n=0 (0.0)
            
            // 左边数码管 (m=1)：显示 整数位 'unit' + 小数点
            seg_data[1] = seven_seg[unit] | DP_CODE; 
            
            // 右边数码管 (m=0)：显示 小数位 'decimal'
            seg_data[0] = seven_seg[decimal];
        }
	}
	
	// 动态扫描 (每 5ms 运行一次)
	P0=0x00;
	seg(m+1,seg_data[m]); 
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
	// 【示例】从 5.0 秒开始倒计时
	n_x(15); 
    
    // (如果您想从 10 开始，请使用 n_x(10))
	
	timer0_init();
	while(1);
}