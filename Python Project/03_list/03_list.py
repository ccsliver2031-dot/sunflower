import pandas as pd
import random
import matplotlib.pyplot as plt
# 隆重请出 AI 算法库中的“线性回归”模型
from sklearn.linear_model import LinearRegression

print("--- 第一阶段：生成带物理规律的训练数据 ---")

tem_val = []
hum_val = []

# 我们生成 50 个数据点让 AI 去学习
for i in range(500):
    t = round(random.uniform(20, 40), 2)
    tem_val.append(t)

    # 悄悄埋入规律：基础湿度 100，温度每升高 1度，湿度下降约 1.5%
    # 并在后面加一点 random.uniform(-2, 2) 作为传感器的“测量噪声”
    h = 100 - (1.5 * t) + random.uniform(-2, 2)
    hum_val.append(round(h, 2))

# 组装成你非常熟悉的 DataFrame
df = pd.DataFrame({'Temperature': tem_val, 'Humidity': hum_val})
print("✅ 数据收集完毕！前 5 条数据如下：")
print(df.head())  # .head() 可以只看前 5 行，防止满屏都是数据

print("\n--- 第二阶段：AI 模型开始训练 (Fit) ---")

# 1. 准备教材：特征数据 X (输入) 和 目标数据 y (输出)
# 注意：Scikit-learn 要求 X 必须是二维表格，所以这里有两层方括号！
X = df[['Temperature']]
y = df['Humidity']

# 2. 召唤一个没有任何经验的“AI 大脑”
model = LinearRegression()

# 3. 核心魔法：喂给它数据，让它自己去寻找规律！（这个动作叫 Fit 拟合/训练）
model.fit(X, y)

print("✅ AI 训练完成！它自己总结出了公式！")
# 你可以打印出 AI 自己算出来的斜率和截距
print(f"AI 认为：温度每升高 1 °C，湿度会改变 {model.coef_[0]:.2f} %")

print("\n--- 第三阶段：让 AI 预测未来 (Predict) ---")

# 假设明天有一股热浪，温度会达到前所未有的 45.0 °C！
# 我们让刚刚训练好的模型去预测一下湿度会跌到多少
# 用 Pandas 包装一下，打上 'Temperature' 的标签，AI 就不会抱怨了
future_temp = pd.DataFrame({'Temperature': [45.0]})
predicted_humidity = model.predict(future_temp)

print(f"🔮 AI 预测报告：当温度达到 45.0 °C 时，湿度将变为 {predicted_humidity[0]:.2f} %")

# --- 第四阶段：把 AI 脑子里的规律画出来 ---
plt.scatter(X, y, color='blue', label='Historical Sensor Data')  # 画出历史数据的散点
plt.plot(X, model.predict(X), color='red', linewidth=2, label='AI Learned Rule (Line)')  # 画出 AI 总结出的规律红线
plt.title("AI Temperature-Humidity Prediction")
plt.xlabel("Temperature (°C)")
plt.ylabel("Humidity (%)")
plt.legend()
plt.show()