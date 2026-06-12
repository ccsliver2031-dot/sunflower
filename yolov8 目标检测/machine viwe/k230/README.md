# OBS + Roboflow YOLO 实时检测

## 依赖安装

```bash
pip install -r requirements.txt
```

## 使用步骤

1. 启动 OBS Studio，添加游戏捕获源
2. OBS 开启虚拟摄像头：工具 → 虚拟摄像头 → 启动
3. 修改 `obs_yolo_detect.py` 中的 `API_KEY`
4. 运行脚本：

```bash
python obs_yolo_detect.py
```

## 配置说明

| 参数 | 说明 | 默认值 |
|------|------|--------|
| API_KEY | Roboflow API Key | 需要替换 |
| MODEL_ID | 模型ID | sanjiaozhou/2 |
| CAMERA_INDEX | 摄像头索引 | 0 |
| SKIP_FRAMES | 跳帧数 | 3 |
| CONFIDENCE_THRESHOLD | 置信度阈值 | 0.5 |

## 获取 API Key

1. 登录 https://roboflow.com
2. 右上角头像 → Settings
3. 复制 API Key

## 快捷键

- `q` - 退出程序
