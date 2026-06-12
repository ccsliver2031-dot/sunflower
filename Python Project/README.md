# Python Project

## 目录规范

### 命名规则
- `序号_项目名` — 如 `01_天气预测系统`
- `99_` 开头 — 临时/测试项目

### 每个项目必须有的文件
- `README.md` — 项目说明
- `requirements.txt` — 依赖清单（`pip freeze > requirements.txt`）
- `venv/` — 虚拟环境（`.gitignore` 中排除）

### 虚拟环境使用
```bash
# 创建（每个项目只需一次）
python -m venv venv

# 激活（每次打开项目都要）
.\venv\Scripts\activate      # Windows PowerShell
source venv/bin/activate     # WSL/Linux

# 退出
deactivate
```

### 项目列表
| 序号 | 项目 | 状态 | 说明 |
|------|------|------|------|
| 01 | 天气预测系统 | 进行中 | ML学习项目，随机森林阶段 |
| 02 | Kaggle | 进行中 | 课程作业+练习 |
| 03 | FreeRTOS学习笔记 | 计划中 | 学习记录 |
| 99 | 临时测试 | - | 随手写的小脚本 |

### 旧项目（未整理）
- `Machine Learning/` — 早期ML练习，暂不动
- `01_Hello World/` ~ `03_list/` — Python基础练习
- `WZU-machine-learning-course-main/` — 课程资料
