from sklearn.ensemble import RandomForestClassifier
from sklearn.datasets import load_wine
from sklearn.model_selection import train_test_split
from sklearn.metrics import accuracy_score
import pandas as pd

# 1. 准备数据
wine = load_wine()
X_train, X_test, y_train, y_test = train_test_split(wine.data, wine.target, test_size=0.3, random_state=42)


def run_rf_experiment(n_trees):
    """训练并返回随机森林的结果"""
    # 初始化模型
    rf = RandomForestClassifier(n_estimators=n_trees, max_depth=4, random_state=42)
    # 训练
    rf.fit(X_train, y_train)
    # 预测
    y_pred = rf.predict(X_test)
    # 计算准确率
    acc = accuracy_score(y_test, y_pred)

    # 获取最重要的前两个特征
    importances = rf.feature_importances_
    feat_importances = pd.Series(importances, index=wine.feature_names).sort_values(ascending=False)

    return acc, feat_importances.head(2)


# --- 开始实验 ---
print("🚀 正在启动随机森林对比实验...\n")

# 跑 50 棵树
acc_50, top_feat_50 = run_rf_experiment(10)
print(f"【实验一：50 棵树】")
print(f"准确率: {acc_50:.2%}")
print(f"核心贡献指标:\n{top_feat_50}\n")

# 跑 100 棵树
acc_100, top_feat_100 = run_rf_experiment(100)
print(f"【实验二：100 棵树】")
print(f"准确率: {acc_100:.2%}")
print(f"核心贡献指标:\n{top_feat_100}\n")

print("--- 实验结论 ---")
if acc_100 > acc_50:
    print("增加树的数量提升了准确率。")
elif acc_100 == acc_50:
    print("树的数量翻倍，但准确率没有变化。模型可能已经遇到了瓶颈。")
else:
    print("100 棵树反而略微下降？这可能是随机性导致的噪声干扰。")