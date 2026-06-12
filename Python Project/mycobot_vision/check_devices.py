# -*- coding: utf-8 -*-
"""
myCobot 280 visual grab - step 1: device detection
"""
import sys
import io
sys.stdout = io.TextIOWrapper(sys.stdout.buffer, encoding='utf-8')

import cv2

def test_camera():
    print("\n[Camera]")
    for i in range(3):
        cap = cv2.VideoCapture(i)
        if cap.isOpened():
            ret, frame = cap.read()
            if ret:
                h, w = frame.shape[:2]
                print(f"  [OK] Camera ID={i} ({w}x{h})")
                cap.release()
                return i
            cap.release()
    print("  [FAIL] No camera found")
    return -1

def test_com_ports():
    print("\n[Serial Ports]")
    import serial.tools.list_ports
    ports = serial.tools.list_ports.comports()
    if not ports:
        print("  [FAIL] No serial ports")
        return []
    
    available = []
    for p in ports:
        print(f"  [OK] {p.device}: {p.description}")
        available.append(p.device)
    return available

if __name__ == "__main__":
    print("=" * 50)
    print("myCobot 280 Visual Grasp - Device Check")
    print("=" * 50)
    
    ports = test_com_ports()
    cam_id = test_camera()
    
    print("\n" + "=" * 50)
    print("Result:")
    if ports:
        print(f"  Arm port candidates: {', '.join(ports)}")
    if cam_id >= 0:
        print(f"  Camera ID: {cam_id}")
    print("=" * 50)
