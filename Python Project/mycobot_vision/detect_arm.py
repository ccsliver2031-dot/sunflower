"""
检测 myCobot 280 机械臂串口
逐一尝试 COM3/4/7/8，发送获取角度指令，看哪个有响应
"""
import serial
import time

COM_PORTS = ['COM3', 'COM4', 'COM7', 'COM8']
BAUD_RATE = 115200

def test_mycobot(port):
    """尝试连接并获取角度"""
    try:
        ser = serial.Serial(port, BAUD_RATE, timeout=1)
        time.sleep(0.5)
        
        # pymycobot 获取角度的指令 (Protocol: FE FE 02 01 FA)
        # 简化：直接发 \xfe\xfe\x02\x01\xfa
        cmd = bytes([0xfe, 0xfe, 0x02, 0x01, 0xfa])
        ser.write(cmd)
        time.sleep(0.3)
        
        response = ser.read(ser.in_waiting)
        ser.close()
        
        if len(response) > 0:
            print(f"  [✓] {port} 有响应 ({len(response)} 字节): {response.hex()}")
            return True
        else:
            print(f"  [✗] {port} 无响应")
            return False
    except Exception as e:
        print(f"  [✗] {port} 错误: {e}")
        return False

print("=" * 50)
print("myCobot 280 串口检测")
print("=" * 50)

for port in COM_PORTS:
    result = test_mycobot(port)

print("\n如果都没响应，可能需要先安装驱动或检查USB连接。")
print("机械臂通常使用 CP2102 或 CH340 芯片，请检查设备管理器中是否有未知设备。")
