# STM32F103RCT6 三电机控制项目

## 硬件引脚分配

### 电机控制（6个定时器通道）
| 电机 | 输出引脚 | 计数引脚 | 定时器 |
|------|---------|---------|--------|
| 电机1 | PC6 | PC7 | TIM3 |
| 电机2 | PA5 | PA6 | TIM2 |
| 电机3 | PA8 | PA7 | TIM1 |

### 通信接口
| 用途 | 串口 | 引脚 |
|------|------|------|
| 串口屏 | USART2 | PA2(TX), PA3(RX) |
| 从站通信 | USART3 | PB10(TX), PB11(RX) |

---

## 串口测试命令格式

### 当前测试：USART2 (PA2/PA3) <-> 电脑

使用串口助手（如SSCOM、PuTTY）连接USART2：
- 波特率：115200
- 数据位：8
- 停止位：1
- 校验位：无

**命令列表：**

| 命令 | 功能 | 示例 |
|------|------|------|
| `TEST` | 测试连接 | 发送 `TEST`，返回 `OK` |
| `M1:PULSES` | 电机1运行指定脉冲数 | `M1:1000` |
| `M1:STOP` | 停止电机1 | `M1:STOP` |
| `M2:PULSES` | 电机2运行指定脉冲数 | `M2:500` |
| `M2:STOP` | 停止电机2 | `M2:STOP` |
| `M3:PULSES` | 电机3运行指定脉冲数 | `M3:200` |
| `M3:STOP` | 停止电机3 | `M3:STOP` |
| `SPEED:FREQ` | 设置PWM频率(Hz) | `SPEED:1000` |

---

## CubeMX配置说明

### 1. 时钟配置
- HSE: 8MHz
- PLL: 9倍频
- 系统时钟: 72MHz
- APB1: 36MHz
- APB2: 72MHz

### 2. 定时器配置

#### TIM1 (电机3)
- 通道1: PWM Generation CH1 (PA8)
- 预分频器: 71 (72MHz/72 = 1MHz)
- 自动重装载: 999 (1MHz/1000 = 1kHz PWM频率)

#### TIM2 (电机2)
- 通道1: PWM Generation CH1 (PA5)
- 通道2: Input Capture CH2 (PA6)
- 参数同TIM1

#### TIM3 (电机1)
- 通道1: PWM Generation CH1 (PC6)
- 通道2: Input Capture CH2 (PC7)
- 参数同TIM1

### 3. 串口配置
- USART2: 115200, 8N1, 用于串口屏
- USART3: 115200, 8N1, 用于从站通信

---

## 编译与烧录

### 编译
```bash
# 使用Keil MDK
# 打开工程，编译即可

# 或使用STM32CubeIDE
# File -> Open Project from File System -> 选择.ioc文件
```

### 烧录
使用ST-Link、J-Link或串口ISP烧录到STM32F103RCT6

---

## 串口测试步骤

1. 使用USB转TTL模块连接电脑与开发板：
   - USB转TTL TX -> 开发板 PA3 (USART2 RX)
   - USB转TTL RX -> 开发板 PA2 (USART2 TX)
   - GND -> GND

2. 打开串口助手软件
3. 设置波特率115200
4. 发送命令测试

### 预期响应
```
发送: TEST
接收: OK

发送: M1:1000
接收: M1 START: 1000

发送: M1:STOP
接收: M1 STOP
```

---

## 项目文件结构

```
02_Printf/
├── Core/
│   └── Src/
│       └── main.c           # 主程序
├── ThreeMotor.ioc          # CubeMX配置文件
└── README.md               # 说明文档
```
