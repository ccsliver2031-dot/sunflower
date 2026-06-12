"""
步骤2: 自动标注 (supervision 核心功能)
使用 YOLO 预训练模型 + supervision 自动框选游戏人物
标注后可手动修正，大幅减少标注工作量
"""
import cv2
import os
import yaml
import shutil
from pathlib import Path

import supervision as sv
from ultralytics import YOLO

# 加载配置
with open("config.yaml", "r", encoding="utf-8") as f:
    config = yaml.safe_load(f)

RAW_DIR = config["capture"]["screenshot_dir"]
ANNOTATED_DIR = config["paths"]["annotated_images"]
DATASET_DIR = config["paths"]["dataset"]
CONF_THRESHOLD = config["auto_annotate"]["confidence_threshold"]
IOU_THRESHOLD = config["auto_annotate"]["iou_threshold"]
TARGET_CLASS = config["auto_annotate"]["target_class"]
CLASSES = config["classes"]


def auto_annotate_images():
    """
    使用 supervision + YOLO 预训练模型自动标注
    YOLO 预训练的 COCO 模型包含 person 类，可用来初步检测游戏人物
    """
    # 收集所有图片
    image_paths = []
    for ext in ("*.jpg", "*.png", "*.bmp"):
        image_paths.extend(Path(RAW_DIR).rglob(ext))

    if not image_paths:
        print(f"未找到图片，请先运行 01_capture.py 采集数据")
        print(f"图片目录: {RAW_DIR}")
        return

    print(f"找到 {len(image_paths)} 张图片")

    # 加载预训练模型
    print(f"加载预训练模型...")
    model = YOLO(config["auto_annotate"]["pretrained_model"])

    # 创建输出目录
    labels_dir = os.path.join(ANNOTATED_DIR, "labels")
    images_dir = os.path.join(ANNOTATED_DIR, "images")
    os.makedirs(labels_dir, exist_ok=True)
    os.makedirs(images_dir, exist_ok=True)

    # 创建 supervision 标注器
    box_annotator = sv.BoxAnnotator(
        thickness=2,
        text_scale=0.5,
    )
    label_annotator = sv.LabelAnnotator(
        text_scale=0.5,
        text_thickness=1,
    )

    annotated_count = 0

    for img_path in image_paths:
        image = cv2.imread(str(img_path))
        if image is None:
            continue

        # YOLO 推理
        results = model(image, conf=CONF_THRESHOLD, iou=IOU_THRESHOLD, verbose=False)[0]

        # 转换为 supervision 格式
        detections = sv.Detections.from_ultralytics(results)

        # 只保留 person 类 (游戏人物)
        mask = detections.class_id == TARGET_CLASS
        detections = detections[mask]

        if len(detections) == 0:
            continue

        # 保存 YOLO 格式标注文件
        h, w = image.shape[:2]
        label_filename = img_path.stem + ".txt"
        label_path = os.path.join(labels_dir, label_filename)

        with open(label_path, "w") as f:
            for i in range(len(detections)):
                # supervision 的 xyxy 格式: [x1, y1, x2, y2]
                x1, y1, x2, y2 = detections.xyxy[i]
                # 转换为 YOLO 格式: class cx cy w h (归一化)
                cx = ((x1 + x2) / 2) / w
                cy = ((y1 + y2) / 2) / h
                bw = (x2 - x1) / w
                bh = (y2 - y1) / h
                f.write(f"0 {cx:.6f} {cy:.6f} {bw:.6f} {bh:.6f}\n")

        # 复制图片到标注目录
        shutil.copy2(str(img_path), os.path.join(images_dir, img_path.name))

        # 生成可视化标注图 (方便检查)
        labels_text = [f"enemy {detections.confidence[i]:.2f}" for i in range(len(detections))]
        annotated_image = box_annotator.annotate(scene=image.copy(), detections=detections)
        annotated_image = label_annotator.annotate(scene=annotated_image, detections=detections, labels=labels_text)

        vis_dir = os.path.join(ANNOTATED_DIR, "visualizations")
        os.makedirs(vis_dir, exist_ok=True)
        cv2.imwrite(os.path.join(vis_dir, img_path.name), annotated_image)

        annotated_count += 1
        if annotated_count % 50 == 0:
            print(f"已标注 {annotated_count} 张...")

    print(f"\n自动标注完成!")
    print(f"  标注图片数: {annotated_count}")
    print(f"  标注文件: {labels_dir}")
    print(f"  可视化检查: {os.path.join(ANNOTATED_DIR, 'visualizations')}")
    print(f"\n请检查可视化目录中的图片，确认标注是否准确")
    print(f"如有错误，可用 labelImg 手动修正: labelimg {images_dir}")


def create_dataset_structure():
    """
    将标注数据组织为 YOLO 训练格式
    dataset/
    ├── images/
    │   ├── train/
    │   └── val/
    ├── labels/
    │   ├── train/
    │   └── val/
    └── data.yaml
    """
    images_src = os.path.join(ANNOTATED_DIR, "images")
    labels_src = os.path.join(ANNOTATED_DIR, "labels")

    if not os.path.exists(images_src):
        print("请先运行自动标注 (选项1)")
        return

    # 创建目录结构
    for split in ("train", "val"):
        os.makedirs(os.path.join(DATASET_DIR, "images", split), exist_ok=True)
        os.makedirs(os.path.join(DATASET_DIR, "labels", split), exist_ok=True)

    # 收集已标注的图片
    label_files = list(Path(labels_src).glob("*.txt"))
    image_extensions = (".jpg", ".png", ".bmp")

    data_pairs = []
    for label_file in label_files:
        for ext in image_extensions:
            img_file = Path(images_src) / (label_file.stem + ext)
            if img_file.exists():
                data_pairs.append((str(img_file), str(label_file)))
                break

    if not data_pairs:
        print("未找到匹配的图片-标注对")
        return

    # 按 80/20 划分训练集和验证集
    import random
    random.shuffle(data_pairs)
    split_idx = int(len(data_pairs) * 0.8)
    train_pairs = data_pairs[:split_idx]
    val_pairs = data_pairs[split_idx:]

    for pairs, split in [(train_pairs, "train"), (val_pairs, "val")]:
        for img_path, label_path in pairs:
            img_name = Path(img_path).name
            label_name = Path(label_path).name
            shutil.copy2(img_path, os.path.join(DATASET_DIR, "images", split, img_name))
            shutil.copy2(label_path, os.path.join(DATASET_DIR, "labels", split, label_name))

    # 生成 data.yaml
    data_yaml = {
        "train": os.path.abspath(os.path.join(DATASET_DIR, "images", "train")),
        "val": os.path.abspath(os.path.join(DATASET_DIR, "images", "val")),
        "nc": len(CLASSES),
        "names": CLASSES,
    }

    yaml_path = os.path.join(DATASET_DIR, "data.yaml")
    with open(yaml_path, "w", encoding="utf-8") as f:
        yaml.dump(data_yaml, f, default_flow_style=False, allow_unicode=True)

    print(f"数据集创建完成!")
    print(f"  训练集: {len(train_pairs)} 张")
    print(f"  验证集: {len(val_pairs)} 张")
    print(f"  配置文件: {yaml_path}")


if __name__ == "__main__":
    print("===== 自动标注 (supervision) =====\n")
    print("  [1] 自动标注图片 (用YOLO预训练模型)")
    print("  [2] 生成YOLO训练数据集")
    print("  [3] 先自动标注，再生成数据集")

    choice = input("\n请选择: ").strip()

    if choice == "1":
        auto_annotate_images()
    elif choice == "2":
        create_dataset_structure()
    elif choice == "3":
        auto_annotate_images()
        print("\n" + "=" * 50)
        create_dataset_structure()
    else:
        print("无效选择")
