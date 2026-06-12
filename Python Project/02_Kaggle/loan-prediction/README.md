# Loan Prediction Data Analysis

## Kaggle竞赛：贷款预测

## 快速开始

```powershell
# 1. 进入项目目录
cd "D:\Python Project\02_Kaggle\loan-prediction"

# 2. 激活虚拟环境
.\venv\Scripts\activate

# 3. 安装依赖（首次）
pip install pandas numpy scikit-learn matplotlib seaborn jupyter

# 4. 导出依赖清单
pip freeze > requirements.txt

# 5. 启动Jupyter
jupyter notebook notebooks/

# 6. 退出虚拟环境
deactivate
```

## 文件结构
```
loan-prediction/
├── venv/              ← 虚拟环境（不要提交Git）
├── data/              ← 数据集
│   ├── train.csv
│   └── test.csv
├── notebooks/         ← Jupyter笔记本
│   └── loan-prediction-data-analysis.ipynb
├── submissions/       ← 提交文件
│   └── submission.csv
├── requirements.txt   ← 依赖清单
└── README.md
```
