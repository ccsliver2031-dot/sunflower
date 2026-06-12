import pandas as pd
import random
# 导入线性回归模型
from sklearn.linear_model import LinearRegression

print("--- 第一阶段：采集电源校准测试数据 ---")

set_voltages = []
actual_voltages = []

# 生成 50 次测试数据
for i in range(50):
    # 单片机设定的目标电压 (0 到 10V)
    v_set = round(random.uniform(0, 10), 2)
    set_voltages.append(v_set)

    # 模拟硬件的真实物理误差：实际电压 = 设定值 * 0.97 + 0.05 + 微小噪声
    v_actual = (v_set * 0.97) + 0.05 + random.uniform(-0.02, 0.02)
    actual_voltages.append(round(v_actual, 2))

# 组装成表格
df = pd.DataFrame({'Set_Voltage': set_voltages, 'Actual_Voltage': actual_voltages})
print("历史校准数据前 5 行：")
print(df.head())

print("\n--- 第二阶段：请你来训练 AI ---")

# TODO 1: 准备特征数据 X (你想让 AI 根据什么来预测？注意这里要用两层方括号提取 DataFrame)
X =df[['Set_Voltage']]

# TODO 2: 准备目标数据 y (你想让 AI 预测出什么真实结果？)
y =df[['Actual_Voltage']]

# TODO 3: 召唤 LinearRegression 线性回归模型，并把它赋值给 model 变量
model =LinearRegression()

# TODO 4: 喂给它 X 和 y，让它自己去寻找误差公式 (Fit拟合)
model.fit(X,y)

print("✅ 模型训练完毕！")

print("\n--- 第三阶段：AI 预测与软件补偿 ---")

# 假设你现在需要电源极其精准地工作在某个状态
# TODO 5: 构造你要预测的输入数据（假设设定电压为 85V。记得把它包装成带表头的 DataFrame 消除红色警告！）
test_case = pd.DataFrame({'Set_Voltage': [8.5]})

# TODO 6: 让模型预测实际输出电压会是多少
prediction =model.predict(test_case)

pure_number = prediction.item()

# 最后帮你打印出预测结果 (prediction 是一个列表，用 [0] 提取里面的数字)
print(f"🔮 AI 预测：当你设定电压为 8.5 V 时，万用表实际测到的电压约为 {pure_number:.2f} V")

# 提取斜率 (权重参数) 和 截距 (偏置参数)
k = model.coef_[0].item()
b = model.intercept_.item()

print(f"\n💡 提取 AI 补偿公式，准备写入单片机：")
print(f"实际电压 = 设定电压 * {k:.4f} + {b:.4f}")
p=8.5*k+b
print(f'实际电压={p:.2f}')