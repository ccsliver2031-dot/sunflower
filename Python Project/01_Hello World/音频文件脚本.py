import serial
import wave
import sys

# ================= 配置区 =================
COM_PORT = 'COM6'  # ⚠️ 确认你的串口号
BAUD_RATE = 921600  # ⚠️ 确认 CubeMX 里的 USART1 是 921600
RECORD_SECONDS = 5  # 录音时长
OUTPUT_FILENAME = "my_voice.wav"


# ==========================================

def record_audio():
    print(f"🔌 打开串口 {COM_PORT}...")
    try:
        ser = serial.Serial(COM_PORT, BAUD_RATE, timeout=1)
    except Exception as e:
        print(f"❌ 串口失败: {e}")
        return

    # STM32 发送的是 32位槽位(4字节)，所以要接的数据量是平时的两倍
    total_bytes = 44100 * 2 * 4 * RECORD_SECONDS
    raw_data = bytearray()

    print(f"\n🎤 开始录音 {RECORD_SECONDS} 秒，请说话...")

    try:
        while len(raw_data) < total_bytes:
            chunk = ser.read(4096)
            if chunk:
                raw_data.extend(chunk)
                progress = len(raw_data) / total_bytes * 100
                sys.stdout.write(f"\r⏳ 进度: {progress:.1f}%")
                sys.stdout.flush()
    except KeyboardInterrupt:
        pass
    finally:
        ser.close()

    print("\n\n⚙️ 正在剥离 32位 槽位填充，重构纯净音频...")

    # --- 核心黑科技：提取真实的 16 位声音 ---
    # raw_data 格式为: 00 00 [数据] [数据] 00 00 [数据] [数据]
    clean_audio = bytearray()
    for i in range(0, len(raw_data) - 3, 4):
        # 丢弃前2个字节(0000)，只取后2个字节的真实音频
        clean_audio.append(raw_data[i + 2])
        clean_audio.append(raw_data[i + 3])

    if len(clean_audio) > 0:
        with wave.open(OUTPUT_FILENAME, 'wb') as wf:
            wf.setnchannels(2)
            wf.setsampwidth(2)
            wf.setframerate(44100)
            wf.writeframes(clean_audio)
        print(f"✅ 大功告成！文件已保存为 {OUTPUT_FILENAME}")
    else:
        print("⚠️ 未收到数据。")


if __name__ == "__main__":
    record_audio()