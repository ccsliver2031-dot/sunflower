"""
OBS + 本地 YOLO 实时检测 + 录制视频
功能：抓取 OBS 画面，YOLO 检测，录制带检测框的视频
"""

import cv2
import sys
import time
import os
from datetime import datetime
import yaml
from ultralytics import YOLO

# 加载配置
with open("../config.yaml", "r", encoding="utf-8") as f:
    config = yaml.safe_load(f)

# ============ 配置区 ============
CAMERA_INDEX = 1                   # OBS 虚拟摄像头索引
SKIP_FRAMES = 1                    # 每N帧检测一次（1=每帧都检测）
CONFIDENCE_THRESHOLD = config["detect"]["confidence_threshold"]
IOU_THRESHOLD = config["detect"]["iou_threshold"]
IMGSZ = config["train"]["imgsz"]
MODEL_PATH = os.path.join("..", config["detect"]["model_path"])
CLASSES = config["classes"]
RECORD_VIDEO = True                # 是否录制视频
VIDEO_DIR = "recordings"           # 视频保存目录

# ============ 初始化 ============
def init_model():
    """加载本地 YOLO 模型"""
    if not os.path.exists(MODEL_PATH):
        print(f"[错误] 模型不存在: {MODEL_PATH}")
        sys.exit(1)
    model = YOLO(MODEL_PATH)
    print(f"模型已加载: {MODEL_PATH}")
    return model


def init_camera(index):
    """初始化摄像头"""
    cap = cv2.VideoCapture(index)
    if not cap.isOpened():
        print(f"[错误] 无法打开摄像头 {index}")
        print("请检查 OBS 虚拟摄像头是否启动")
        sys.exit(1)
    
    width = int(cap.get(cv2.CAP_PROP_FRAME_WIDTH))
    height = int(cap.get(cv2.CAP_PROP_FRAME_HEIGHT))
    fps = cap.get(cv2.CAP_PROP_FPS)
    print(f"摄像头已连接: {width}x{height} @ {fps:.1f}fps")
    return cap, width, height, fps


def init_video_writer(width, height, fps):
    """初始化视频录制器"""
    if not RECORD_VIDEO:
        return None
    
    # 创建录制目录
    os.makedirs(VIDEO_DIR, exist_ok=True)
    
    # 生成文件名
    timestamp = datetime.now().strftime("%Y%m%d_%H%M%S")
    filename = os.path.join(VIDEO_DIR, f"detection_{timestamp}.mp4")
    
    # 创建视频写入器
    fourcc = cv2.VideoWriter_fourcc(*'mp4v')
    writer = cv2.VideoWriter(filename, fourcc, fps, (width, height))
    
    print(f"视频将保存到: {filename}")
    return writer


def detect_frame(model, frame):
    """本地模型检测单帧"""
    try:
        results = model(frame, conf=CONFIDENCE_THRESHOLD, iou=IOU_THRESHOLD, imgsz=IMGSZ, verbose=False)[0]
        detections = []
        for box in results.boxes:
            x1, y1, x2, y2 = box.xyxy[0].tolist()
            conf = box.conf[0].item()
            cls_id = int(box.cls[0].item())
            cls_name = CLASSES[cls_id] if cls_id < len(CLASSES) else f"class_{cls_id}"
            detections.append({
                'x': (x1 + x2) / 2,
                'y': (y1 + y2) / 2,
                'width': x2 - x1,
                'height': y2 - y1,
                'confidence': conf,
                'class': cls_name,
            })
        return detections
    except Exception as e:
        print(f"[检测错误] {e}")
        return []


def draw_detections(frame, detections):
    """绘制检测结果"""
    target = None
    
    for pred in detections:
        conf = pred['confidence']
        if conf < CONFIDENCE_THRESHOLD:
            continue
        
        cx = int(pred['x'])
        cy = int(pred['y'])
        w = int(pred['width'])
        h = int(pred['height'])
        cls = pred['class']
        
        x1 = int(cx - w / 2)
        y1 = int(cy - h / 2)
        x2 = int(cx + w / 2)
        y2 = int(cy + h / 2)
        
        color = (0, 0, 255) if cls == 'enemy' else (0, 255, 0)
        
        # 画检测框（加粗）
        cv2.rectangle(frame, (x1, y1), (x2, y2), color, 3)
        
        # 画中心点 + 十字准星
        cv2.circle(frame, (cx, cy), 8, (0, 0, 255), -1)
        cv2.drawMarker(frame, (cx, cy), (0, 0, 255), 
                       cv2.MARKER_CROSS, 25, 3)
        
        # 画标签（更大更清晰）
        label = f"{cls} {conf:.2f}"
        (tw, th), _ = cv2.getTextSize(label, cv2.FONT_HERSHEY_SIMPLEX, 0.8, 2)
        cv2.rectangle(frame, (x1, y1 - th - 15), (x1 + tw + 10, y1), color, -1)
        cv2.putText(frame, label, (x1 + 5, y1 - 8),
                    cv2.FONT_HERSHEY_SIMPLEX, 0.8, (255, 255, 255), 2)
        
        if target is None or conf > target['confidence']:
            target = pred
    
    return frame, target


def main():
    print("=" * 50)
    print("  OBS + 本地 YOLO 实时检测 + 视频录制")
    print("=" * 50)
    print(f"模型: {MODEL_PATH}")
    print(f"输入尺寸: {IMGSZ}")
    print(f"检测频率: 每 {SKIP_FRAMES} 帧")
    print(f"置信度阈值: {CONFIDENCE_THRESHOLD}")
    print(f"录制视频: {'开启' if RECORD_VIDEO else '关闭'}")
    print("按 'q' 退出 | 按 's' 截图")
    print("=" * 50)
    
    model = init_model()
    cap, width, height, fps = init_camera(CAMERA_INDEX)
    writer = init_video_writer(width, height, fps)
    
    frame_count = 0
    detections = []
    fps_list = []
    last_time = time.time()
    
    print("\n开始检测...\n")
    
    while True:
        ret, frame = cap.read()
        if not ret:
            print("[错误] 无法读取画面")
            break
        
        frame_count += 1
        
        # 检测
        if frame_count % SKIP_FRAMES == 0:
            detections = detect_frame(model, frame)
        
        # 绘制
        frame, target = draw_detections(frame, detections)
        
        # FPS
        current_time = time.time()
        fps = 1.0 / (current_time - last_time) if (current_time - last_time) > 0 else 0
        last_time = current_time
        fps_list.append(fps)
        if len(fps_list) > 30:
            fps_list.pop(0)
        avg_fps = sum(fps_list) / len(fps_list)
        
        # 显示信息
        cv2.putText(frame, f"FPS: {avg_fps:.1f}", (10, 30),
                    cv2.FONT_HERSHEY_SIMPLEX, 1, (0, 255, 0), 2)
        cv2.putText(frame, f"Targets: {len(detections)}", (10, 70),
                    cv2.FONT_HERSHEY_SIMPLEX, 1, (0, 255, 0), 2)
        
        if RECORD_VIDEO:
            cv2.putText(frame, "REC", (width - 80, 30),
                        cv2.FONT_HERSHEY_SIMPLEX, 1, (0, 0, 255), 3)
        
        # 录制视频
        if writer:
            writer.write(frame)
        
        # 打印检测信息
        if target:
            cx = int(target['x'])
            cy = int(target['y'])
            print(f"\r检测到: {target['class']} | "
                  f"置信度: {target['confidence']:.2f} | "
                  f"位置: ({cx}, {cy}) | "
                  f"FPS: {avg_fps:.1f} | "
                  f"帧数: {frame_count}", end="", flush=True)
        
        cv2.imshow('OBS + YOLO Detection', frame)
        
        key = cv2.waitKey(1) & 0xFF
        if key == ord('q'):
            print("\n\n用户退出")
            break
        elif key == ord('s'):
            # 截图
            screenshot_name = os.path.join(VIDEO_DIR, f"screenshot_{frame_count}.jpg")
            cv2.imwrite(screenshot_name, frame)
            print(f"\n截图已保存: {screenshot_name}")
    
    # 清理
    cap.release()
    if writer:
        writer.release()
        print(f"视频已保存到: {VIDEO_DIR}/")
    cv2.destroyAllWindows()
    print("程序结束")


if __name__ == '__main__':
    main()
