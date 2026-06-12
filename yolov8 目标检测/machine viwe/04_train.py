"""
步骤4: 训练 YOLOv8 模型
"""
import yaml
from ultralytics import YOLO

with open("config.yaml", "r", encoding="utf-8") as f:
    config = yaml.safe_load(f)


def train():
    """训练自定义敌人检测模型"""
    data_yaml = f"{config['paths']['dataset']}/data.yaml"
    model_name = config["train"]["model"]

    print(f"加载预训练模型: {model_name}")
    model = YOLO(model_name)

    print(f"开始训练...")
    print(f"  epochs: {config['train']['epochs']}")
    print(f"  imgsz: {config['train']['imgsz']}")
    print(f"  batch: {config['train']['batch']}")
    print(f"  device: {config['train']['device']}")
    print()

    results = model.train(
        data=data_yaml,
        epochs=config["train"]["epochs"],
        imgsz=config["train"]["imgsz"],
        batch=config["train"]["batch"],
        device=config["train"]["device"],
        project=config["paths"]["runs"],
        name="enemy_detect",
        exist_ok=True,
        patience=10,          # 早停: 10个epoch无改善则停止
        save=True,
        save_period=10,       # 每10个epoch保存一次
        plots=True,           # 生成训练曲线图
        workers=4,
    )

    print(f"\n训练完成!")
    print(f"  最佳模型: {config['paths']['runs']}/enemy_detect/weights/best.pt")
    print(f"  训练曲线图: {config['paths']['runs']}/enemy_detect/")


def evaluate():
    """评估模型性能"""
    model_path = f"{config['paths']['runs']}/enemy_detect/weights/best.pt"
    data_yaml = f"{config['paths']['dataset']}/data.yaml"

    print(f"加载模型: {model_path}")
    model = YOLO(model_path)

    print("正在评估...")
    metrics = model.val(data=data_yaml)

    print(f"\n评估结果:")
    print(f"  mAP50:    {metrics.box.map50:.4f}")
    print(f"  mAP50-95: {metrics.box.map:.4f}")
    print(f"  Precision: {metrics.box.mp:.4f}")
    print(f"  Recall:    {metrics.box.mr:.4f}")


if __name__ == "__main__":
    print("===== YOLOv8 训练 =====\n")
    print("  [1] 开始训练")
    print("  [2] 评估模型")

    choice = input("\n请选择: ").strip()

    if choice == "1":
        train()
    elif choice == "2":
        evaluate()
    else:
        print("无效选择")
