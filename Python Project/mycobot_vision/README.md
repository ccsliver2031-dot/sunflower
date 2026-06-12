# myCobot 280 Visual Grasp

基于 myCobot 280 for Arduino 的视觉抓取系统

## 硬件
- myCobot 280 (COM5, CH340, baud=1000000)
- 夹爪
- 摄像头 (ID=0, 640x480)

## 文件说明
- `check_devices.py` - 设备检测
- `test_arm.py` - 机械臂基础控制测试
- `vision_grab.py` - 视觉抓取主程序 (待开发)

## 使用
```bash
.\venv\Scripts\python test_arm.py
```

## 学习路线
1. 基础控制 (pymycobot)
2. 正逆运动学
3. 视觉识别 (YOLOv8)
4. 手眼标定
5. 抓取集成
