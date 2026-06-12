# -*- coding: utf-8 -*-
"""Debug myCobot - with timeout protection"""
import sys, io
sys.stdout = io.TextIOWrapper(sys.stdout.buffer, encoding='utf-8')
sys.stdout.flush()

import serial
import time

# Only test CH340 port, skip Bluetooth
PORTS = ['COM5']
BAUDS = [115200, 9600, 1000000]

CMD_GET_ANGLES = bytes([0xfe, 0xfe, 0x02, 0x01, 0xfa])

print("Scanning COM5 only (skip Bluetooth ports)...", flush=True)
print("=" * 50, flush=True)

for port in PORTS:
    for baud in BAUDS:
        try:
            print(f"  Trying {port} @ {baud}...", end="", flush=True)
            ser = serial.Serial(port, baud, timeout=0.5, write_timeout=0.5)
            time.sleep(0.2)
            ser.reset_input_buffer()
            ser.write(CMD_GET_ANGLES)
            time.sleep(0.3)
            resp = ser.read(100)
            ser.close()
            
            if len(resp) > 0:
                print(f" HIT! {len(resp)} bytes -> {resp.hex()}", flush=True)
            else:
                print(f" no response", flush=True)
        except Exception as e:
            print(f" ERROR: {e}", flush=True)

print("=" * 50, flush=True)
print("Done. If no HIT, check:", flush=True)
print("  1. Arm power LED is on", flush=True)
print("  2. USB cable is secure", flush=True)
print("  3. Try unplugging and replugging USB", flush=True)
