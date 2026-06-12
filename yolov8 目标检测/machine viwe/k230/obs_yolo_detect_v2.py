"""
OBS + 本地 YOLO 实时检测 + 录制视频 + 自动采集数据
功能：抓取 OBS 画面，YOLO 检测，录制带检测框的视频
      边运行边采集训练数据（主动学习）
"""

import cv2
import sys
import time
import os
import json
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

# ============ 数据采集配置 ============
COLLECT_DATA = True                # 是否开启数据采集
DATA_DIR = "../data/collected"     # 采集数据保存目录
# 采集条件：
# 1. 低置信度帧（模型不确定）→ 值得人工检查标注
# 2. 手动按 D 保存当前帧
# 3. 每 N 帧自动保存一张（场景覆盖）
LOW_CONF_MIN = 0.15                # 低于此阈值认为是"无检测"，不保存
LOW_CONF_MAX = 0.50                # 此范围内的低置信度检测 = 模型不确定，值得采集
AUTO_SAVE_INTERVAL = 300           # 每 N 帧自动保存一张（覆盖不同场景）
COLLECT_COOLDOWN = 2.0             # 采集冷却时间（秒），避免连续保存相似帧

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
    
    os.makedirs(VIDEO_DIR, exist_ok=True)
    timestamp = datetime.now().strftime("%Y%m%d_%H%M%S")
    filename = os.path.join(VIDEO_DIR, f"detection_{timestamp}.mp4")
    
    fourcc = cv2.VideoWriter_fourcc(*'mp4v')
    writer = cv2.VideoWriter(filename, fourcc, fps, (width, height))
    
    print(f"视频将保存到: {filename}")
    return writer


def init_data_collector():
    """初始化数据采集目录"""
    if not COLLECT_DATA:
        return None, None
    
    img_dir = os.path.join(DATA_DIR, "images")
    label_dir = os.path.join(DATA_DIR, "labels")
    os.makedirs(img_dir, exist_ok=True)
    os.makedirs(label_dir, exist_ok=True)
    
    print(f"数据采集已开启")
    print(f"  图片保存: {img_dir}")
    print(f"  标签保存: {label_dir}")
    print(f"  低置信度范围: {LOW_CONF_MIN} ~ {LOW_CONF_MAX}")
    print(f"  自动保存间隔: 每 {AUTO_SAVE_INTERVAL} 帧")
    return img_dir, label_dir


def save_sample(frame, detections, frame_count, img_dir, label_dir, reason="auto"):
    """保存一帧数据（图片 + YOLO 格式标签）"""
    timestamp = datetime.now().strftime("%Y%m%d_%H%M%S_%f")[:-3]
    filename = f"{reason}_{frame_count}_{timestamp}"
    
    # 保存图片
    img_path = os.path.join(img_dir, f"{filename}.jpg")
    cv2.imwrite(img_path, frame, [cv2.IMWRITE_JPEG_QUALITY, 95])
    
    # 保存 YOLO 格式标签
    h, w = frame.shape[:2]
    label_path = os.path.join(label_dir, f"{filename}.txt")
    
    with open(label_path, 'w') as f:
        for det in detections:
            cls_name = det['class']
            if cls_name not in CLASSES:
                continue
            cls_id = CLASSES.index(cls_name)
            # YOLO 格式: class_id center_x center_y width height (归一化到图片宽高)
            cx_norm = det['x'] / w
            cy_norm = det['y'] / h
            dw_norm = det['width'] / w
            dh_norm = det['height'] / h
            f.write(f"{cls_id} {cx_norm:.6f} {cy_norm:.6f} {dw_norm:.6f} {dh_norm:.6f}\n")
    
    # 同时保存检测信息的 json（方便后续审查）
    info_path = os.path.join(DATA_DIR, "info", f"{filename}.json")
    os.makedirs(os.path.dirname(info_path), exist_ok=True)
    with open(info_path, 'w') as f:
        json.dump({
            'frame': frame_count,
            'reason': reason,
            'detections': detections,
            'timestamp': timestamp,
        }, f, indent=2, default=str)
    
    return filename


def detect_frame(model, frame):
    """本地模型检测单帧"""
    try:
        results = model(frame, conf=LOW_CONF_MIN, iou=IOU_THRESHOLD, imgsz=IMGSZ, verbose=False)[0]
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
        
        cv2.rectangle(frame, (x1, y1), (x2, y2), color, 3)
        cv2.circle(frame, (cx, cy), 8, (0, 0, 255), -1)
        cv2.drawMarker(frame, (cx, cy), (0, 0, 255), 
                       cv2.MARKER_CROSS, 25, 3)
        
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
    print("  OBS + 本地 YOLO 实时检测 + 数据采集")
    print("=" * 50)
    print(f"模型: {MODEL_PATH}")
    print(f"输入尺寸: {IMGSZ}")
    print(f"检测频率: 每 {SKIP_FRAMES} 帧")
    print(f"置信度阈值: {CONFIDENCE_THRESHOLD}")
    print(f"录制视频: {'开启' if RECORD_VIDEO else '关闭'}")
    print(f"数据采集: {'开启' if COLLECT_DATA else '关闭'}")
    print()
    print("操作说明:")
    print("  Q - 退出")
    print("  S - 截图")
    print("  D - 手动保存当前帧为训练数据")
    print("  C - 开启/关闭自动采集")
    print("=" * 50)
    
    model = init_model()
    cap, width, height, fps = init_camera(CAMERA_INDEX)
    writer = init_video_writer(width, height, fps)
    img_dir, label_dir = init_data_collector()
    
    frame_count = 0
    detections = []
    fps_list = []
    last_time = time.time()
    last_collect_time = 0
    collected_count = 0
    auto_collect_enabled = True
    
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
        
        # ===== 数据采集逻辑 =====
        current_time = time.time()
        if COLLECT_DATA and auto_collect_enabled and img_dir:
            should_save = False
            reason = ""
            
            # 条件1: 低置信度检测（模型不确定，可能漏检或误检）
            low_conf_dets = [d for d in detections if LOW_CONF_MIN <= d['confidence'] <= LOW_CONF_MAX]
            if low_conf_dets and (current_time - last_collect_time) > COLLECT_COOLDOWN:
                should_save = True
                reason = "lowconf"
            
            # 条件2: 定时自动保存（场景覆盖）
            elif frame_count % AUTO_SAVE_INTERVAL == 0:
                should_save = True
                reason = "auto"
            
            if should_save:
                fname = save_sample(frame, detections, frame_count, img_dir, label_dir, reason)
                collected_count += 1
                last_collect_time = current_time
                print(f"\n[采集 #{collected_count}] {fname} ({reason})")
        
        # 绘制
        frame, target = draw_detections(frame, detections)
        
        # FPS
        fps_val = 1.0 / (current_time - last_time) if (current_time - last_time) > 0 else 0
        last_time = current_time
        fps_list.append(fps_val)
        if len(fps_list) > 30:
            fps_list.pop(0)
        avg_fps = sum(fps_list) / len(fps_list)
        
        # 显示信息
        cv2.putText(frame, f"FPS: {avg_fps:.1f}", (10, 30),
                    cv2.FONT_HERSHEY_SIMPLEX, 1, (0, 255, 0), 2)
        cv2.putText(frame, f"Targets: {len([d for d in detections if d['confidence'] >= CONFIDENCE_THRESHOLD])}", (10, 70),
                    cv2.FONT_HERSHEY_SIMPLEX, 1, (0, 255, 0), 2)
        
        # 采集状态显示
        if COLLECT_DATA:
            status = "ON" if auto_collect_enabled else "OFF"
            color = (0, 255, 0) if auto_collect_enabled else (0, 0, 255)
            cv2.putText(frame, f"Collect: {status} ({collected_count})", (10, 110),
                        cv2.FONT_HERSHEY_SIMPLEX, 0.8, color, 2)
        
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
                  f"帧数: {frame_count} | "
                  f"已采集: {collected_count}", end="", flush=True)
        
        cv2.imshow('OBS + YOLO Detection', frame)
        
        key = cv2.waitKey(1) & 0xFF
        if key == ord('q'):
            print("\n\n用户退出")
            break
        elif key == ord('s'):
            screenshot_name = os.path.join(VIDEO_DIR, f"screenshot_{frame_count}.jpg")
            cv2.imwrite(screenshot_name, frame)
            print(f"\n截图已保存: {screenshot_name}")
        elif key == ord('d'):
            # 手动采集
            if COLLECT_DATA and img_dir:
                fname = save_sample(frame, detections, frame_count, img_dir, label_dir, "manual")
                collected_count += 1
                last_collect_time = current_time
                print(f"\n[手动采集 #{collected_count}] {fname}")
        elif key == ord('c'):
            # 切换自动采集
            auto_collect_enabled = not auto_collect_enabled
            status = "开启" if auto_collect_enabled else "关闭"
            print(f"\n自动采集已{status}")
    
    # 清理
    cap.release()
    if writer:
        writer.release()
        print(f"视频已保存到: {VIDEO_DIR}/")
    cv2.destroyAllWindows()
    
    print(f"\n本次共采集 {collected_count} 张样本")
    print(f"采集数据目录: {DATA_DIR}")
    print("提示: 采集的数据需要人工审查/标注后再加入训练集")
    print("程序结束")


if __name__ == '__main__':
    main()
