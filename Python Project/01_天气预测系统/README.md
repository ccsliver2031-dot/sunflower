# 天气预测系统

## 当前阶段
随机森林，目标：推进到XGBoost/LightGBM

## 快速开始（Windows PowerShell）

```bash
# 1. 创建虚拟环境
python -m venv venv

# 2. 激活
.\venv\Scripts\activate

# 3. 安装依赖（首次）
pip install -r requirements.txt

# 4. 如果还没有requirements.txt，手动装
pip install pandas scikit-learn matplotlib jupyter

# 5. 导出依赖
pip freeze > requirements.txt

# 6. 退出虚拟环境
deactivate
```

## 文件说明
- `venv/` — 虚拟环境（不要提交到Git）
- `requirements.txt` — 依赖清单
- `data/` — 数据集
- `notebooks/` — Jupyter笔记本
- `src/` — 源代码
