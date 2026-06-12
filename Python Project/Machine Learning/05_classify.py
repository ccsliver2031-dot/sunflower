import serial
import pandas as pd
import random
from sklearn.linear_model import LogisticRegression

print("--- ⚙️ 步骤 1：训练 AI (光电传感器专用版本) ---")
als_list, ps_list, status = [], [], []

# 模拟造数据：这次我们教 AI 认识“光”和“空间”
for i in range(200):
    if random.choice([0, 1]) == 1:
        # 有人摸/遮挡：光线暗(0-10)，距离极近(500-1023)
        als_list.append(random.randint(0, 10))
        ps_list.append(random.randint(500, 1023))
        status.append(1)
    else:
        # 没人摸：光线正常(50-1000)，距离远(0-20)
        als_list.append(random.randint(50, 1000))
        ps_list.append(random.randint(0, 20))
        status.append(0)

# 瞬间训练模型：找出光照与距离的 2D 决策边界
df = pd.DataFrame({'ALS': als_list, 'PS': ps_list, 'Status': status})
model = LogisticRegression()
model.fit(df[['ALS', 'PS']], df['Status'])
print("✅ AI 训练完毕！已经掌握光学与红外反射规律！\n")

print("--- 🔌 步骤 2：开启 50Hz 零延迟电竞模式 ---")
COM_PORT = 'COM6'  # ⚠️ 请确认并替换为你实际的串口号
BAUD_RATE = 115200

try:
    ser = serial.Serial(COM_PORT, BAUD_RATE, timeout=1)
    print(f"✅ 连接成功！当前刷新率: 50Hz | 物理延迟: 接近 0 毫秒\n")

    while True:
        raw_data = ser.readline().decode('utf-8').strip()
        if raw_data:
            try:
                parts = raw_data.split(',')
                if len(parts) == 2:
                    current_als = int(parts[0])
                    current_ps = int(parts[1])

                    # 硬件够快，直接把拿到的当前绝对值喂给 AI！
                    test_case = pd.DataFrame({'ALS': [current_als], 'PS': [current_ps]})
                    prediction = model.predict(test_case).item()

                    if prediction == 1:
                        # 覆盖打印 (\r)，视觉拉满
                        print(f"🚨 警报触发！光照:{current_als:4d} | 接近:{current_ps:4d} => 🖐️ 绝对有人摸我！")
                    else:
                        print(f"🟢 正常监听... 光照:{current_als:4d} | 接近:{current_ps:4d} => 🍃 没毛病      ")

            except ValueError:
                pass

except KeyboardInterrupt:
    print("\n\n🛑 监测结束，串口已断开。")
    ser.close()