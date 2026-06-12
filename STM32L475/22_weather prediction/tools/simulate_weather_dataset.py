#!/usr/bin/env python3
from pathlib import Path
import argparse
import csv
import math
import random
import re
import zipfile
from datetime import datetime, timedelta
from xml.sax.saxutils import escape

import pandas as pd


HEADERS = [
    "timestamp",
    "temp_c",
    "hum_pct",
    "lux",
    "surface_pressure_hpa",
    "weather_code",
]
GROUP_TO_WMO_CODE = {
    0: 0,
    1: 2,
    2: 3,
    3: 61,
}


def group_weather_code(code):
    code = int(code)
    if code in (0, 1):
        return 0
    if code == 2:
        return 1
    if code == 3:
        return 2
    if 51 <= code <= 67 or 80 <= code <= 82:
        return 3
    return 2


def read_xlsx_without_openpyxl(path):
    def strip_tags(text):
        return re.sub(r"<[^>]+>", "", text)

    def unescape(text):
        return (
            text.replace("&lt;", "<")
            .replace("&gt;", ">")
            .replace("&amp;", "&")
            .replace("&quot;", '"')
            .replace("&apos;", "'")
        )

    with zipfile.ZipFile(path) as zf:
        shared = []
        if "xl/sharedStrings.xml" in zf.namelist():
            shared_xml = zf.read("xl/sharedStrings.xml").decode("utf-8", errors="ignore")
            for item in re.findall(r"<si[^>]*>(.*?)</si>", shared_xml, re.S):
                shared.append(unescape("".join(re.findall(r"<t[^>]*>(.*?)</t>", item, re.S))))

        sheet_xml = zf.read("xl/worksheets/sheet1.xml").decode("utf-8", errors="ignore")
        rows = []
        for row_xml in re.findall(r"<row[^>]*>(.*?)</row>", sheet_xml, re.S):
            cells = []
            for attrs, body in re.findall(r"<c([^>]*)>(.*?)</c>", row_xml, re.S):
                inline = re.search(r"<is>(.*?)</is>", body, re.S)
                v = re.search(r"<v>(.*?)</v>", body, re.S)
                value = ""
                if inline:
                    value = unescape(strip_tags(inline.group(1)))
                elif v:
                    value = v.group(1)
                    if 't="s"' in attrs:
                        value = shared[int(value)]
                cells.append(value)
            if cells:
                rows.append(cells)

    return pd.DataFrame(rows[1:], columns=rows[0])


def load_history(path):
    path = Path(path)
    if path.suffix.lower() == ".csv":
        df = pd.read_csv(path)
    else:
        try:
            df = pd.read_excel(path)
        except ImportError:
            df = read_xlsx_without_openpyxl(path)

    for col in ["temperature_2m", "relative_humidity_2m", "surface_pressure", "shortwave_radiation", "weather_code"]:
        df[col] = pd.to_numeric(df[col], errors="coerce")
    return df.dropna().reset_index(drop=True)


def lux_from_shortwave(shortwave_w_m2, weather_group, rng):
    # Outdoor daylight is roughly 100-130 lux per W/m2. Board placement,
    # sensor angle, shell shadow and indoor use can heavily attenuate it.
    attenuation = {
        0: 0.85,
        1: 0.72,
        2: 0.45,
        3: 0.28,
    }.get(weather_group, 0.45)
    lux = shortwave_w_m2 * 120.0 * attenuation
    lux += rng.gauss(0.0, max(20.0, lux * 0.08))
    return max(0.0, lux)


def simulate_rows(history, days, interval_minutes, seed):
    rng = random.Random(seed)
    total_rows = int(days * 24 * 60 / interval_minutes)
    start = datetime.now().replace(second=0, microsecond=0)
    rows = []

    for i in range(total_rows):
        timestamp = start + timedelta(minutes=i * interval_minutes)
        base = history.iloc[i % len(history)]
        hour = timestamp.hour + timestamp.minute / 60.0
        daily_phase = math.sin((hour - 6.0) / 24.0 * 2.0 * math.pi)
        weather_group = group_weather_code(base["weather_code"])
        # Add a few plausible rainy periods so the demo classifier has a rain
        # class even if the short history window happened to be mostly dry.
        if i % 290 in range(0, 18):
            weather_group = 3

        temp = float(base["temperature_2m"]) + 0.6 * daily_phase + rng.gauss(0, 0.25)
        hum = float(base["relative_humidity_2m"]) - 2.0 * daily_phase + rng.gauss(0, 1.5)
        if weather_group == 3:
            temp -= rng.uniform(0.4, 1.8)
            hum += rng.uniform(8.0, 22.0)
        hum = min(100.0, max(0.0, hum))
        press = float(base["surface_pressure"]) + rng.gauss(0, 0.25)
        if weather_group == 3:
            press -= rng.uniform(1.5, 5.0)
        lux = lux_from_shortwave(float(base["shortwave_radiation"]), weather_group, rng)

        # Store WMO-compatible labels so the training script can group them:
        # 0 clear, 2 partly_cloudy, 3 overcast, 61 rain.
        rows.append([
            timestamp.isoformat(timespec="minutes"),
            round(temp, 2),
            round(hum, 2),
            round(lux, 2),
            round(press, 2),
            GROUP_TO_WMO_CODE.get(weather_group, 3),
        ])
    return rows


def cell_ref(row, col):
    name = ""
    col += 1
    while col:
        col, rem = divmod(col - 1, 26)
        name = chr(65 + rem) + name
    return f"{name}{row}"


def write_xlsx(path, rows):
    path = Path(path)
    path.parent.mkdir(parents=True, exist_ok=True)
    all_rows = [HEADERS] + rows
    sheet_rows = []

    for r_idx, row in enumerate(all_rows, start=1):
        cells = []
        for c_idx, value in enumerate(row):
            ref = cell_ref(r_idx, c_idx)
            if isinstance(value, (int, float)) and math.isfinite(value):
                cells.append(f'<c r="{ref}"><v>{value}</v></c>')
            else:
                cells.append(f'<c r="{ref}" t="inlineStr"><is><t>{escape(str(value))}</t></is></c>')
        sheet_rows.append(f'<row r="{r_idx}">{"".join(cells)}</row>')

    sheet_xml = (
        '<?xml version="1.0" encoding="UTF-8" standalone="yes"?>'
        '<worksheet xmlns="http://schemas.openxmlformats.org/spreadsheetml/2006/main"><sheetData>'
        + "".join(sheet_rows)
        + "</sheetData></worksheet>"
    )
    content_types = (
        '<?xml version="1.0" encoding="UTF-8" standalone="yes"?>'
        '<Types xmlns="http://schemas.openxmlformats.org/package/2006/content-types">'
        '<Default Extension="rels" ContentType="application/vnd.openxmlformats-package.relationships+xml"/>'
        '<Default Extension="xml" ContentType="application/xml"/>'
        '<Override PartName="/xl/workbook.xml" ContentType="application/vnd.openxmlformats-officedocument.spreadsheetml.sheet.main+xml"/>'
        '<Override PartName="/xl/worksheets/sheet1.xml" ContentType="application/vnd.openxmlformats-officedocument.spreadsheetml.worksheet+xml"/>'
        "</Types>"
    )
    rels = (
        '<?xml version="1.0" encoding="UTF-8" standalone="yes"?>'
        '<Relationships xmlns="http://schemas.openxmlformats.org/package/2006/relationships">'
        '<Relationship Id="rId1" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/officeDocument" Target="xl/workbook.xml"/>'
        "</Relationships>"
    )
    workbook = (
        '<?xml version="1.0" encoding="UTF-8" standalone="yes"?>'
        '<workbook xmlns="http://schemas.openxmlformats.org/spreadsheetml/2006/main" '
        'xmlns:r="http://schemas.openxmlformats.org/officeDocument/2006/relationships">'
        '<sheets><sheet name="simulated_weather" sheetId="1" r:id="rId1"/></sheets></workbook>'
    )
    workbook_rels = (
        '<?xml version="1.0" encoding="UTF-8" standalone="yes"?>'
        '<Relationships xmlns="http://schemas.openxmlformats.org/package/2006/relationships">'
        '<Relationship Id="rId1" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/worksheet" Target="worksheets/sheet1.xml"/>'
        "</Relationships>"
    )

    with zipfile.ZipFile(path, "w", compression=zipfile.ZIP_DEFLATED) as zf:
        zf.writestr("[Content_Types].xml", content_types)
        zf.writestr("_rels/.rels", rels)
        zf.writestr("xl/workbook.xml", workbook)
        zf.writestr("xl/_rels/workbook.xml.rels", workbook_rels)
        zf.writestr("xl/worksheets/sheet1.xml", sheet_xml)


def write_csv(path, rows):
    path = Path(path)
    path.parent.mkdir(parents=True, exist_ok=True)
    with path.open("w", newline="", encoding="utf-8-sig") as f:
        writer = csv.writer(f)
        writer.writerow(HEADERS)
        writer.writerows(rows)


def main():
    parser = argparse.ArgumentParser(description="Simulate STM32 weather sensor dataset.")
    parser.add_argument("--history", default="tools/weather_history.xlsx")
    parser.add_argument("--days", type=float, default=30)
    parser.add_argument("--interval-minutes", type=int, default=10)
    parser.add_argument("--seed", type=int, default=22)
    parser.add_argument("--csv", default="data/simulated_weather_dataset.csv")
    parser.add_argument("--xlsx", default="data/simulated_weather_dataset.xlsx")
    args = parser.parse_args()

    history = load_history(args.history)
    rows = simulate_rows(history, args.days, args.interval_minutes, args.seed)
    write_csv(args.csv, rows)
    write_xlsx(args.xlsx, rows)
    print(f"rows: {len(rows)}")
    print(f"csv:  {args.csv}")
    print(f"xlsx: {args.xlsx}")


if __name__ == "__main__":
    main()
