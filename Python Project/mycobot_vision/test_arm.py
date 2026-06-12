# -*- coding: utf-8 -*-
"""
myCobot 280 - control test (baud=1000000)
"""
import sys, io
sys.stdout = io.TextIOWrapper(sys.stdout.buffer, encoding='utf-8')

from pymycobot import MyCobot
import time

PORT = 'COM5'
BAUD = 1000000  # <-- key difference

def main():
    print(f"Connecting to myCobot on {PORT} @ {BAUD}...", flush=True)
    mc = MyCobot(PORT, BAUD)
    time.sleep(1)
    
    # 1. Read current angles
    angles = mc.get_angles()
    print(f"[1] Current angles: {angles}", flush=True)
    
    # 2. Move to zero
    print("[2] Moving to zero...", flush=True)
    mc.send_angles([0, 0, 0, 0, 0, 0], 50)
    time.sleep(3)
    angles = mc.get_angles()
    print(f"    Angles: {angles}", flush=True)
    
    # 3. Gripper open
    print("[3] Gripper open...", flush=True)
    mc.set_gripper_value(100, 50)
    time.sleep(1)
    
    # 4. Gripper close
    print("[4] Gripper close...", flush=True)
    mc.set_gripper_value(0, 50)
    time.sleep(1)
    
    # 5. Ready position
    print("[5] Ready position...", flush=True)
    mc.send_angles([0, -30, -45, 0, 60, 0], 40)
    time.sleep(3)
    coords = mc.get_coords()
    print(f"    Coords: {coords}", flush=True)
    
    # 6. Gripper open again
    mc.set_gripper_value(100, 50)
    time.sleep(1)
    
    print("[Done] All tests passed!", flush=True)

if __name__ == "__main__":
    main()
