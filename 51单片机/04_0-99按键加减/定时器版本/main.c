#include<reg51.h>

// --- 定义 ---
unsigned char code seven_seg[] = {0x3F,0x06,0x5B,0x4F,0x66,0x6D,0x7D,0x07, 0x7F, 0x6F};
sbit KEY_1=P3^1; // 增加
sbit KEY_2=P3^0; // 减少
sbit P2_2=P2^2;
sbit P2_3=P2^3;
sbit P2_4=P2^4;

// --- 全局变量 ---
unsigned char count = 0; // 0-99 计数器
#define DEBOUNCE_MS 10   // 按键消抖时间 (毫秒)

// --- 函数声明 ---
void Init_Timer0(void);
void seg(unsigned char i, unsigned char j);

// ------------------------------------------------------------------
// 主函数
// ------------------------------------------------------------------
void main()
{
	Init_Timer0(); // 1. 初始化定时器0
	while (1)
	{
		// 主循环现在是空的!
		// 所有工作都在 Timer0_ISR 中断服务程序中完成
	}
}

void Init_Timer0(void)
{
	TMOD = 0x01;  // T0工作在模式1 (16位定时器)
	
	// 1ms 定时器初值 (12MHz晶振)
	// 65536 - 1000 = 64536 = 0xFC18
	TH0 = 0xFC;
	TL0 = 0x18;
	
	EA = 1;   // 开启总中断
	ET0 = 1;  // 开启T0中断
	TR0 = 1;  // 启动T0
}

void seg(unsigned char i, unsigned char j)
{
	i--;
	P2_2=i&0x01;
	P2_3=(i>>1)&0x01;
	P2_4=(i>>2)&0x01;
	P0=seven_seg[j];
}


void Timer0_ISR() interrupt 1
{
	// 数码管扫描用变量
	static unsigned char display_pos = 1; // 1 = 十位, 2 = 个位
	unsigned char shi, ge;
	
	// 按键1 (增加) 的状态变量
	static unsigned char key1_FSM_state = 0; // 0=空闲, 1=消抖, 2=确认按下
	static unsigned char key1_timer = 0;
	
	// 按键2 (减少) 的状态变量
	static unsigned char key2_FSM_state = 0;
	static unsigned char key2_timer = 0;
	


	// --- 1. 重装定时器初值, 准备下一次1ms中断 ---
	TH0 = 0xFC;
	TL0 = 0x18;
	
	// --- 2. 数码管动态扫描 ---
	
	// 从'count'计算十位和个位
	shi = count / 10;
	ge = count % 10;

	P0 = 0x00; // 消影
	
	if (display_pos == 1)
	{
		seg(1, ge);     // 在第1位显示十位数
		display_pos = 2; // 下次切换到第2位
	}
	else
	{
		seg(2, shi);      // 在第2位显示个位数
		display_pos = 1; // 下次切换到第1位
	}
		
	// === 状态机: 按键1 (增加) ===
	switch (key1_FSM_state)
	{
		case 0: // 0. 空闲 (等待按下)
			if (KEY_1 == 0) {
				key1_FSM_state = 1; // 键被按下, 进入消抖
				key1_timer = 0;
			}
			break;
		
		case 1: // 1. 消抖 (计时)
			if (KEY_1 == 0) {
				key1_timer++;
				if (key1_timer >= DEBOUNCE_MS) { // 持续按下超过10ms
					key1_FSM_state = 2; // 确认按下
					
					// *** 执行加法动作 ***
					count++;
					if (count > 99) count = 0;
					// **********************
				}
			} else {
				key1_FSM_state = 0; // 抖动, 立即返回空闲
			}
			break;
			
		case 2: // 2. 确认按下 (等待释放)
			if (KEY_1 != 0) {
				key1_FSM_state = 0; // 按键已释放, 返回空闲
			}
			break;
	}
	
	switch (key2_FSM_state)
	{
		case 0: // 0. 空闲 (等待按下)
			if (KEY_2 == 0) {
				key2_FSM_state = 1; // 键被按下, 进入消抖
				key2_timer = 0;
			}
			break;
		
		case 1: // 1. 消抖 (计时)
			if (KEY_2 == 0) {
				key2_timer++;
				if (key2_timer >= DEBOUNCE_MS) {
					key2_FSM_state = 2;
					
					// *** 执行减法动作 (已修复下溢BUG) ***
					if (count > 0)
					{
						count--;
					}
					// ************************************
				}
			} else {
				key2_FSM_state = 0;
			}
			break;
			
		case 2: // 2. 确认按下 (等待释放)
			if (KEY_2 != 0) {
				key2_FSM_state = 0;
			}
			break;
	}
}