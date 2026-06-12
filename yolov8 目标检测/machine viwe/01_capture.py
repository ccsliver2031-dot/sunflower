"""
步骤1: 数据采集
- 方式1: 游戏中按快捷键截图
- 方式2: 从录屏视频中抽帧
"""
import cv2
import os
import yaml
import time
from pathlib import Path
from datetime import datetime

# 加载配置
with open("config.yaml", "r", encoding="utf-8") as f:
    config = yaml.safe_load(f)

SCREENSHOT_DIR = config["capture"]["screenshot_dir"]
VIDEO_DIR = config["capture"]["video_dir"]
FRAME_INTERVAL = config["capture"]["frame_interval"]

# 创建目录
os.makedirs(SCREENSHOT_DIR, exist_ok=True)
os.makedirs(VIDEO_DIR, exist_ok=True)


def capture_from_screen():
    """
    方式1: 实时屏幕截图
    按 S 键截图保存，按 Q 键退出
    运行此脚本后切换到游戏窗口
    """
    import numpy as np

    print("=" * 50)
    print("屏幕截图模式")
    print("切换到游戏窗口后，回到此终端按:")
    print("  S = 截图保存")
    print("  Q = 退出")
    print("=" * 50)

    # 使用 mss 进行高速屏幕捕获
    try:
        import mss
        use_mss = True
    except ImportError:
        use_mss = False
        print("提示: 安装 mss 可加速截图: pip install mss")

    count = len(list(Path(SCREENSHOT_DIR).glob("*.jpg")))

    if use_mss:
        with mss.mss() as sct:
            monitor = sct.monitors[1]  # 主显示器
            while True:
                key = input("\n按 S 截图，按 Q 退出: ").strip().upper()
                if key == "Q":
                    break
                elif key == "S":
                    img = sct.grab(monitor)
                    frame = np.array(img)
                    frame = cv2.cvtColor(frame, cv2.COLOR_BGRA2BGR)
                    filename = f"screen_{count:04d}.jpg"
                    filepath = os.path.join(SCREENSHOT_DIR, filename)
                    cv2.imwrite(filepath, frame)
                    print(f"已保存: {filepath}")
                    count += 1
    else:
        print("请先安装 mss: pip install mss")
        print("或使用方式2: 从视频抽帧")


def extract_frames_from_video(video_path=None):
    """
    方式2: 从录屏视频中抽帧
    """
    if video_path is None:
        # 列出视频目录中的文件
        videos = list(Path(VIDEO_DIR).glob("*.*"))
        videos = [v for v in videos if v.suffix.lower() in (".mp4", ".avi", ".mkv", ".mov")]

        if not videos:
            print(f"请将游戏录屏放入: {VIDEO_DIR}")
            print("支持格式: mp4, avi, mkv, mov")
            return

        print("可用视频:")
        for i, v in enumerate(videos):
            print(f"  [{i}] {v.name}")

        idx = int(input("选择视频编号: "))
        video_path = str(videos[idx])

    print(f"正在处理: {video_path}")
    cap = cv2.VideoCapture(video_path)

    if not cap.isOpened():
        print(f"无法打开视频: {video_path}")
        return

    total_frames = int(cap.get(cv2.CAP_PROP_FRAME_COUNT))
    fps = cap.get(cv2.CAP_PROP_FPS)
    duration = total_frames / fps if fps > 0 else 0

    print(f"总帧数: {total_frames}, FPS: {fps:.1f}, 时长: {duration:.1f}秒")
    print(f"抽帧间隔: 每 {FRAME_INTERVAL} 帧取 1 帧")
    print(f"预计抽取: {total_frames // FRAME_INTERVAL} 帧")

    output_dir = os.path.join(SCREENSHOT_DIR, "from_video")
    os.makedirs(output_dir, exist_ok=True)

    count = 0
    saved = 0
    while True:
        ret, frame = cap.read()
        if not ret:
            break

        if count % FRAME_INTERVAL == 0:
            filename = f"frame_{saved:05d}.jpg"
            filepath = os.path.join(output_dir, filename)
            cv2.imwrite(filepath, frame)
            saved += 1

            if saved % 100 == 0:
                print(f"已抽取 {saved} 帧...")

        count += 1

    cap.release()
    print(f"完成! 共抽取 {saved} 帧，保存至: {output_dir}")


def show_stats():
    """显示数据统计"""
    raw_dir = config["paths"]["raw_images"]
    total = 0
    for root, dirs, files in os.walk(raw_dir):
        total += len([f for f in files if f.lower().endswith((".jpg", ".png", ".bmp"))])
    print(f"\n当前原始图片总数: {total}")


if __name__ == "__main__":
    print("===== 三角洲行动 敌人检测 - 数据采集 =====\n")
    print("选择采集方式:")
    print("  [1] 实时屏幕截图 (推荐)")
    print("  [2] 从录屏视频抽帧")
    print("  [3] 查看数据统计")

    choice = input("\n请选择 (1/2/3): ").strip()

    if choice == "1":
        capture_from_screen()
    elif choice == "2":
        extract_frames_from_video()
    elif choice == "3":
        show_stats()
    else:
        print("无效选择")
