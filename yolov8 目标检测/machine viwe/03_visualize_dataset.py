"""
步骤3: 数据集可视化检查 (supervision)
在训练前检查标注是否正确
"""
import cv2
import os
import yaml
import random
from pathlib import Path

import supervision as sv

with open("config.yaml", "r", encoding="utf-8") as f:
    config = yaml.safe_load(f)

DATASET_DIR = config["paths"]["dataset"]
CLASSES = config["classes"]


def visualize_dataset(split="train", num_samples=16):
    """随机展示数据集中的标注结果"""
    images_dir = os.path.join(DATASET_DIR, "images", split)
    labels_dir = os.path.join(DATASET_DIR, "labels", split)

    if not os.path.exists(images_dir):
        print(f"数据集不存在，请先运行 02_auto_annotate.py")
        return

    # 收集图片
    image_paths = []
    for ext in ("*.jpg", "*.png", "*.bmp"):
        image_paths.extend(Path(images_dir).glob(ext))

    if not image_paths:
        print("未找到图片")
        return

    # 随机采样
    samples = random.sample(image_paths, min(num_samples, len(image_paths)))

    # supervision 标注器
    box_annotator = sv.BoxAnnotator(thickness=2)
    label_annotator = sv.LabelAnnotator(text_scale=0.5, text_thickness=1)

    print(f"正在可视化 {len(samples)} 张图片的标注...")

    for img_path in samples:
        image = cv2.imread(str(img_path))
        if image is None:
            continue

        h, w = image.shape[:2]
        label_path = Path(labels_dir) / (img_path.stem + ".txt")

        if not label_path.exists():
            print(f"  警告: {img_path.name} 没有对应标注文件")
            continue

        # 读取 YOLO 格式标注
        boxes = []
        class_ids = []
        with open(label_path, "r") as f:
            for line in f:
                parts = line.strip().split()
                if len(parts) >= 5:
                    cls_id = int(parts[0])
                    cx, cy, bw, bh = float(parts[1]), float(parts[2]), float(parts[3]), float(parts[4])
                    x1 = (cx - bw / 2) * w
                    y1 = (cy - bh / 2) * h
                    x2 = (cx + bw / 2) * w
                    y2 = (cy + bh / 2) * h
                    boxes.append([x1, y1, x2, y2])
                    class_ids.append(cls_id)

        if not boxes:
            continue

        import numpy as np
        detections = sv.Detections(
            xyxy=np.array(boxes, dtype=np.float32),
            class_id=np.array(class_ids),
        )

        labels = [CLASSES[cid] for cid in class_ids]
        annotated = box_annotator.annotate(scene=image.copy(), detections=detections)
        annotated = label_annotator.annotate(scene=annotated, detections=detections, labels=labels)

        # 缩小显示
        scale = 0.6
        display = cv2.resize(annotated, (int(w * scale), int(h * scale)))
        cv2.imshow("Dataset Visualization", display)
        key = cv2.waitKey(0)
        if key == ord('q'):
            break

    cv2.destroyAllWindows()


def show_statistics():
    """显示数据集统计信息"""
    for split in ("train", "val"):
        labels_dir = os.path.join(DATASET_DIR, "labels", split)
        if not os.path.exists(labels_dir):
            continue

        label_files = list(Path(labels_dir).glob("*.txt"))
        total_boxes = 0
        for lf in label_files:
            with open(lf, "r") as f:
                total_boxes += len(f.readlines())

        print(f"  {split}: {len(label_files)} 张图片, {total_boxes} 个标注框")


if __name__ == "__main__":
    print("===== 数据集可视化 =====\n")
    show_statistics()
    print()
    print("  [1] 可视化训练集")
    print("  [2] 可视化验证集")

    choice = input("\n请选择: ").strip()
    if choice == "1":
        visualize_dataset("train")
    elif choice == "2":
        visualize_dataset("val")
