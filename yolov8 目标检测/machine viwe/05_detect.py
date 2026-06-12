"""
步骤5: 推理检测 (supervision 可视化)
在游戏截图/视频上运行敌人检测
"""
import cv2
import os
import yaml
import time
from pathlib import Path

import supervision as sv
from ultralytics import YOLO

with open("config.yaml", "r", encoding="utf-8") as f:
    config = yaml.safe_load(f)

MODEL_PATH = config["detect"]["model_path"]
CONF_THRESHOLD = config["detect"]["confidence_threshold"]
IOU_THRESHOLD = config["detect"]["iou_threshold"]
CLASSES = config["classes"]


def load_model():
    """加载训练好的模型"""
    if not os.path.exists(MODEL_PATH):
        print(f"模型不存在: {MODEL_PATH}")
        print("请先运行 04_train.py 训练模型")
        return None
    return YOLO(MODEL_PATH)


def detect_image(image_path):
    """检测单张图片"""
    model = load_model()
    if model is None:
        return

    image = cv2.imread(image_path)
    if image is None:
        print(f"无法读取图片: {image_path}")
        return

    # YOLO 推理
    results = model(image, conf=CONF_THRESHOLD, iou=IOU_THRESHOLD, verbose=False)[0]

    # 转换为 supervision 格式
    detections = sv.Detections.from_ultralytics(results)

    if len(detections) == 0:
        print("未检测到敌人")
    else:
        print(f"检测到 {len(detections)} 个敌人:")
        for i in range(len(detections)):
            conf = detections.confidence[i]
            x1, y1, x2, y2 = detections.xyxy[i]
            print(f"  [{i+1}] 置信度: {conf:.2f}, 位置: ({x1:.0f},{y1:.0f})-({x2:.0f},{y2:.0f})")

    # supervision 可视化
    box_annotator = sv.BoxAnnotator(thickness=2, color=sv.Color.RED)
    label_annotator = sv.LabelAnnotator(
        text_scale=0.6,
        text_thickness=2,
        text_color=sv.Color.WHITE,
        text_position=sv.Position.TOP_LEFT,
    )

    labels = [f"{CLASSES[detections.class_id[i]]} {detections.confidence[i]:.2f}" for i in range(len(detections))]
    annotated = box_annotator.annotate(scene=image.copy(), detections=detections)
    annotated = label_annotator.annotate(scene=annotated, detections=detections, labels=labels)

    # 保存结果
    output_path = "detection_result.jpg"
    cv2.imwrite(output_path, annotated)
    print(f"\n结果已保存: {output_path}")

    # 显示
    cv2.imshow("Enemy Detection", annotated)
    cv2.waitKey(0)
    cv2.destroyAllWindows()


def detect_video(video_path):
    """检测视频/实时摄像头"""
    model = load_model()
    if model is None:
        return

    cap = cv2.VideoCapture(video_path)
    if not cap.isOpened():
        print(f"无法打开视频: {video_path}")
        return

    # supervision 标注器
    box_annotator = sv.BoxAnnotator(thickness=2, color=sv.Color.RED)
    label_annotator = sv.LabelAnnotator(
        text_scale=0.6,
        text_thickness=2,
        text_color=sv.Color.WHITE,
    )

    # FPS 计算
    fps_monitor = sv.FPSMonitor()

    print("视频检测中... 按 Q 退出")

    while True:
        ret, frame = cap.read()
        if not ret:
            break

        fps_monitor.tick()

        # 推理
        results = model(frame, conf=CONF_THRESHOLD, iou=IOU_THRESHOLD, verbose=False)[0]
        detections = sv.Detections.from_ultralytics(results)

        # 标注
        labels = [f"{CLASSES[detections.class_id[i]]} {conf:.2f}" for i, conf in enumerate(detections.confidence)]
        annotated = box_annotator.annotate(scene=frame.copy(), detections=detections)
        annotated = label_annotator.annotate(scene=annotated, detections=detections, labels=labels)

        # 显示 FPS
        fps = fps_monitor.fps
        cv2.putText(annotated, f"FPS: {fps:.1f}", (10, 30),
                    cv2.FONT_HERSHEY_SIMPLEX, 1, (0, 255, 0), 2)

        cv2.imshow("Enemy Detection", annotated)
        if cv2.waitKey(1) & 0xFF == ord('q'):
            break

    cap.release()
    cv2.destroyAllWindows()


def detect_screen_realtime():
    """实时屏幕检测 (游戏检测)"""
    model = load_model()
    if model is None:
        return

    try:
        import mss
        import numpy as np
    except ImportError:
        print("请安装 mss: pip install mss")
        return

    box_annotator = sv.BoxAnnotator(thickness=2, color=sv.Color.RED)
    label_annotator = sv.LabelAnnotator(text_scale=0.6, text_thickness=2, text_color=sv.Color.WHITE)
    fps_monitor = sv.FPSMonitor()

    print("实时屏幕检测... 切换到游戏窗口，按 Q 退出")

    with mss.mss() as sct:
        monitor = sct.monitors[1]

        while True:
            img = sct.grab(monitor)
            frame = np.array(img)
            frame = cv2.cvtColor(frame, cv2.COLOR_BGRA2BGR)

            fps_monitor.tick()

            results = model(frame, conf=CONF_THRESHOLD, iou=IOU_THRESHOLD, verbose=False)[0]
            detections = sv.Detections.from_ultralytics(results)

            labels = [f"{CLASSES[detections.class_id[i]]} {conf:.2f}" for i, conf in enumerate(detections.confidence)]
            annotated = box_annotator.annotate(scene=frame.copy(), detections=detections)
            annotated = label_annotator.annotate(scene=annotated, detections=detections, labels=labels)

            fps = fps_monitor.fps
            cv2.putText(annotated, f"FPS: {fps:.1f}", (10, 30),
                        cv2.FONT_HERSHEY_SIMPLEX, 1, (0, 255, 0), 2)

            cv2.imshow("Enemy Detection", annotated)
            if cv2.waitKey(1) & 0xFF == ord('q'):
                break

    cv2.destroyAllWindows()


if __name__ == "__main__":
    print("===== 敌人检测 =====\n")
    print("  [1] 检测单张图片")
    print("  [2] 检测视频文件")
    print("  [3] 实时屏幕检测 (需要 mss)")

    choice = input("\n请选择: ").strip()

    if choice == "1":
        path = input("输入图片路径: ").strip()
        detect_image(path)
    elif choice == "2":
        path = input("输入视频路径: ").strip()
        detect_video(path)
    elif choice == "3":
        detect_screen_realtime()
    else:
        print("无效选择")
