#include "stm32f10x.h"
#include "Delay.h"


// --- PWM 初始化函数 ---
// 这里我们配置 TIM2_CH1 (对应引脚 PA0)
void PWM_Init(void)
{
    // -------------------------------------------------------------
    // 第一步：开启时钟 (最关键的一步)
    // -------------------------------------------------------------
    // 1. 开启 TIM2 的时钟
    // 【坑点警告】：定时器 TIM2~7 是挂在 APB1 (低速总线) 上的！
    // 如果你写成 APB2，定时器永远不会动。
    RCC_APB1PeriphClockCmd(RCC_APB1Periph_TIM2, ENABLE);

    // 2. 开启 GPIOA 的时钟
    // GPIO 是挂在 APB2 (高速总线) 上的。
    RCC_APB2PeriphClockCmd(RCC_APB2Periph_GPIOA, ENABLE);

    // -------------------------------------------------------------
    // 第二步：配置 GPIO (PA0)
    // -------------------------------------------------------------
    GPIO_InitTypeDef GPIO_InitStructure;
    // 【关键模式】：GPIO_Mode_AF_PP (复用推挽输出)
    // 解释：普通的推挽输出(Out_PP)是由 CPU 的 ODR 寄存器控制高低电平。
    // 但现在我们要把控制权移交给“片上外设 TIM2”，让定时器来控制引脚，这叫“复用”。
    GPIO_InitStructure.GPIO_Mode = GPIO_Mode_AF_PP; 
    GPIO_InitStructure.GPIO_Pin = GPIO_Pin_0;
    GPIO_InitStructure.GPIO_Speed = GPIO_Speed_50MHz;
    GPIO_Init(GPIOA, &GPIO_InitStructure);

    // -------------------------------------------------------------
    // 第三步：配置 TIM2 的时基单元 (决定频率)
    // -------------------------------------------------------------
    // 公式：PWM频率 = 72M / (PSC+1) / (ARR+1)
    // 目标：1kHz (人眼看不出闪烁，适合调光)
    // 设定：ARR(重装值) = 100-1  (分为100级亮度)
    // 计算：PSC(预分频) = 720-1
    // 验证：72,000,000 / 720 / 100 = 1000 Hz
    TIM_TimeBaseInitTypeDef TIM_TimeBaseStructure;
    TIM_TimeBaseStructure.TIM_Period = 100 - 1;     // ARR
    TIM_TimeBaseStructure.TIM_Prescaler = 720 - 1;  // PSC
    TIM_TimeBaseStructure.TIM_ClockDivision = TIM_CKD_DIV1;
    TIM_TimeBaseStructure.TIM_CounterMode = TIM_CounterMode_Up; // 向上计数
    TIM_TimeBaseInit(TIM2, &TIM_TimeBaseStructure);

    // -------------------------------------------------------------
    // 第四步：配置输出比较通道 (决定占空比)
    // -------------------------------------------------------------
    TIM_OCInitTypeDef TIM_OCInitStructure;
    TIM_OCStructInit(&TIM_OCInitStructure); // 给结构体赋默认值，防止乱码
    
    TIM_OCInitStructure.TIM_OCMode = TIM_OCMode_PWM1; // PWM模式1
    TIM_OCInitStructure.TIM_OutputState = TIM_OutputState_Enable; // 开启输出
    TIM_OCInitStructure.TIM_OCPolarity = TIM_OCPolarity_High;     // 极性：高电平有效
    // 意思：当 计数值 < 比较值(CCR) 时，输出高电平。
    // 所以 CCR 越大，高电平时间越长，灯越亮（假设高电平点亮）。
    
    TIM_OC1Init(TIM2, &TIM_OCInitStructure); // 初始化通道 1 (PA0)

    // -------------------------------------------------------------
    // 第五步：启动定时器
    // -------------------------------------------------------------
    TIM_Cmd(TIM2, ENABLE);
}

// --- 硬件统一初始化 ---
void Hardware_Init(void)
{
    PWM_Init(); // 调用上面的 PWM 配置
}

int main(void)
{
    Hardware_Init(); // 初始化硬件

    uint16_t pwm_value = 0; // 当前亮度值 (0~100)
    int8_t step = 1;        // 步进方向 (+1 变亮, -1 变暗)

    while (1)
    {
        // 核心函数：修改 CCR (Capture Compare Register) 的值
        // 这个值决定了当前的占空比
        TIM_SetCompare1(TIM2, pwm_value);

        // 呼吸逻辑：来回改变 pwm_value
        pwm_value += step;

        if (pwm_value >= 100) {
            step = -1; // 达到最亮(100)，开始变暗
        }
        else if (pwm_value == 0) {
            step = 1;  // 达到最暗(0)，开始变亮
        }

        // 延时决定呼吸的速度
        // 延时越短，呼吸越急促；延时越长，呼吸越平缓
        Delay_ms(15); 
    }
}

