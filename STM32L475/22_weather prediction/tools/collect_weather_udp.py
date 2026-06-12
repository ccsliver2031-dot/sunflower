import argparse
import csv
import json
import socket
from datetime import datetime
from pathlib import Path


DEFAULT_FIELDS = [
    "timestamp",
    "temp_c",
    "hum_pct",
    "lux",
    "prox",
    "press_hpa",
    "bme280_ok",
    "source_ip",
]


def parse_packet(text):
    data = json.loads(text)
    ok = data.get("ok") or {}
    return {
        "timestamp": datetime.now().isoformat(timespec="seconds"),
        "temp_c": data.get("temp_c"),
        "hum_pct": data.get("hum_pct"),
        "lux": data.get("lux"),
        "prox": data.get("prox"),
        "press_hpa": data.get("press_hpa"),
        "bme280_ok": ok.get("bme280"),
    }


def append_csv(path, row):
    exists = path.exists()
    with path.open("a", newline="", encoding="utf-8") as f:
        writer = csv.DictWriter(f, fieldnames=DEFAULT_FIELDS)
        if not exists:
            writer.writeheader()
        writer.writerow(row)


def append_xlsx(path, row):
    try:
        from openpyxl import Workbook, load_workbook
    except ImportError:
        return False

    if path.exists():
        wb = load_workbook(path)
        ws = wb.active
    else:
        wb = Workbook()
        ws = wb.active
        ws.title = "weather"
        ws.append(DEFAULT_FIELDS)

    ws.append([row.get(field) for field in DEFAULT_FIELDS])
    wb.save(path)
    return True


def main():
    parser = argparse.ArgumentParser(description="Collect weather JSON packets from STM32 RT-Thread UDP sender.")
    parser.add_argument("--host", default="0.0.0.0", help="local bind address")
    parser.add_argument("--port", type=int, default=8080, help="local UDP port")
    parser.add_argument("--csv", default="data/wifi_weather_dataset.csv", help="CSV output path")
    parser.add_argument("--xlsx", default="data/wifi_weather_dataset.xlsx", help="XLSX output path")
    args = parser.parse_args()

    csv_path = Path(args.csv)
    xlsx_path = Path(args.xlsx)
    csv_path.parent.mkdir(parents=True, exist_ok=True)
    xlsx_path.parent.mkdir(parents=True, exist_ok=True)

    sock = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
    sock.bind((args.host, args.port))
    print(f"listening on udp://{args.host}:{args.port}")
    print(f"csv:  {csv_path}")
    print(f"xlsx: {xlsx_path} (requires openpyxl)")

    while True:
        packet, addr = sock.recvfrom(1024)
        text = packet.decode("utf-8", errors="replace").strip()
        try:
            row = parse_packet(text)
            row["source_ip"] = addr[0]
        except Exception as exc:
            print(f"skip invalid packet from {addr[0]}: {text!r} ({exc})")
            continue

        append_csv(csv_path, row)
        xlsx_ok = append_xlsx(xlsx_path, row)
        print(row, "xlsx=ok" if xlsx_ok else "xlsx=skipped")


if __name__ == "__main__":
    main()
