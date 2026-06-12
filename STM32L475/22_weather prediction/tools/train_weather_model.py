#!/usr/bin/env python3
from pathlib import Path
import argparse
import json
import re
import zipfile

import joblib
import numpy as np
import pandas as pd
from sklearn.ensemble import RandomForestClassifier
from sklearn.metrics import accuracy_score, classification_report
from sklearn.model_selection import train_test_split


FEATURE_COLUMNS = [
    "temperature_2m",
    "relative_humidity_2m",
    "surface_pressure",
    "shortwave_radiation",
]
TARGET_COLUMN = "weather_code"
SENSOR_COLUMN_ALIASES = {
    "temp_c": "temperature_2m",
    "hum_pct": "relative_humidity_2m",
    "surface_pressure_hpa": "surface_pressure",
    "lux": "shortwave_radiation",
}


WMO_LABELS = {
    0: "clear",
    1: "mainly_clear",
    2: "partly_cloudy",
    3: "overcast",
    45: "fog",
    48: "rime_fog",
    51: "light_drizzle",
    53: "drizzle",
    55: "heavy_drizzle",
    61: "light_rain",
    63: "rain",
    65: "heavy_rain",
    71: "light_snow",
    73: "snow",
    75: "heavy_snow",
    80: "light_showers",
    81: "showers",
    82: "heavy_showers",
    95: "thunderstorm",
}

GROUP_LABELS = {
    0: "clear",
    1: "partly_cloudy",
    2: "overcast",
    3: "rain",
    4: "snow",
    5: "fog",
    6: "thunderstorm",
}


def c_float(value):
    text = f"{float(value):.8g}"
    if "e" not in text.lower() and "." not in text:
        text += ".0"
    return f"{text}f"


def c_ident(name):
    return "".join(ch if ch.isalnum() else "_" for ch in name)


def group_weather_code(code):
    code = int(code)
    if code in (0, 1):
        return 0
    if code == 2:
        return 1
    if code == 3:
        return 2
    if code in (45, 48):
        return 5
    if 51 <= code <= 67 or 80 <= code <= 82:
        return 3
    if 71 <= code <= 77 or 85 <= code <= 86:
        return 4
    if 95 <= code <= 99:
        return 6
    return 2


def load_dataset(path, target_mode):
    path = Path(path)
    if path.suffix.lower() == ".csv":
        df = pd.read_csv(path)
    else:
        try:
            df = pd.read_excel(path)
        except ImportError:
            df = read_xlsx_without_openpyxl(path)
    df = df.rename(columns={k: v for k, v in SENSOR_COLUMN_ALIASES.items() if k in df.columns})
    missing = [c for c in FEATURE_COLUMNS + [TARGET_COLUMN] if c not in df.columns]
    if missing:
        raise SystemExit(f"Missing columns in {path}: {missing}")

    df = df[FEATURE_COLUMNS + [TARGET_COLUMN]].dropna()
    df[TARGET_COLUMN] = df[TARGET_COLUMN].astype(int)
    if target_mode == "grouped":
        df[TARGET_COLUMN] = df[TARGET_COLUMN].map(group_weather_code).astype(int)
    return df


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
                parts = re.findall(r"<t[^>]*>(.*?)</t>", item, re.S)
                shared.append(unescape("".join(parts)))

        sheet_xml = zf.read("xl/worksheets/sheet1.xml").decode("utf-8", errors="ignore")
        rows = []
        for row_xml in re.findall(r"<row[^>]*>(.*?)</row>", sheet_xml, re.S):
            cells = []
            for attrs, body in re.findall(r"<c([^>]*)>(.*?)</c>", row_xml, re.S):
                value = ""
                inline = re.search(r"<is>(.*?)</is>", body, re.S)
                v = re.search(r"<v>(.*?)</v>", body, re.S)
                if inline:
                    value = unescape(strip_tags(inline.group(1)))
                elif v:
                    value = v.group(1)
                    if 't="s"' in attrs:
                        value = shared[int(value)]
                cells.append(value)
            if cells:
                rows.append(cells)

    if not rows:
        raise SystemExit(f"No rows found in {path}")
    return pd.DataFrame(rows[1:], columns=rows[0])


def train_model(df):
    x = df[FEATURE_COLUMNS].astype(float).to_numpy()
    y = df[TARGET_COLUMN].astype(int).to_numpy()

    # A deliberately small forest: easy to export and small enough for STM32L475.
    model = RandomForestClassifier(
        n_estimators=7,
        max_depth=4,
        min_samples_leaf=3,
        random_state=22,
        class_weight="balanced",
    )

    stratify = y if len(set(y)) > 1 and min(np.bincount(np.searchsorted(np.unique(y), y))) >= 2 else None
    x_train, x_test, y_train, y_test = train_test_split(
        x, y, test_size=0.25, random_state=22, stratify=stratify
    )
    model.fit(x_train, y_train)

    y_pred = model.predict(x_test)
    print(f"rows: {len(df)}")
    print(f"classes: {sorted(set(y.tolist()))}")
    print(f"accuracy: {accuracy_score(y_test, y_pred):.4f}")
    print(classification_report(y_test, y_pred, zero_division=0))
    return model


def emit_tree_function(tree, tree_index, class_values):
    lines = [f"static int tree_{tree_index}(const WeatherFeatures *x)", "{"]
    t = tree.tree_

    def walk(node, indent):
        prefix = "  " * indent
        left = t.children_left[node]
        right = t.children_right[node]
        if left == right:
            class_index = int(np.argmax(t.value[node][0]))
            label = int(class_values[class_index])
            lines.append(f"{prefix}return {label};")
            return

        feature = FEATURE_COLUMNS[t.feature[node]]
        field = {
            "temperature_2m": "temp_c",
            "relative_humidity_2m": "hum_pct",
            "surface_pressure": "surface_pressure_hpa",
            "shortwave_radiation": "light_w_m2",
        }[feature]
        threshold = c_float(t.threshold[node])
        lines.append(f"{prefix}if (x->{field} <= {threshold})")
        lines.append(f"{prefix}{{")
        walk(left, indent + 1)
        lines.append(f"{prefix}}}")
        lines.append(f"{prefix}else")
        lines.append(f"{prefix}{{")
        walk(right, indent + 1)
        lines.append(f"{prefix}}}")

    walk(0, 1)
    lines.append("}")
    return "\n".join(lines)


def export_c(model, out_c, out_h, target_mode):
    out_c = Path(out_c)
    out_h = Path(out_h)
    out_c.parent.mkdir(parents=True, exist_ok=True)
    out_h.parent.mkdir(parents=True, exist_ok=True)

    class_values = model.classes_.astype(int)
    label_source = GROUP_LABELS if target_mode == "grouped" else WMO_LABELS
    labels = {int(c): label_source.get(int(c), f"weather_{int(c)}") for c in class_values}

    h_text = """#ifndef WEATHER_MODEL_H
#define WEATHER_MODEL_H

#ifdef __cplusplus
extern "C" {
#endif

typedef struct
{
  float temp_c;
  float hum_pct;
  float surface_pressure_hpa;
  float light_w_m2;
} WeatherFeatures;

int WeatherModel_Predict(const WeatherFeatures *x);
const char *WeatherModel_Label(int weather_code);

#ifdef __cplusplus
}
#endif

#endif
"""

    tree_functions = [emit_tree_function(est, i, class_values) for i, est in enumerate(model.estimators_)]
    votes_size = max(int(max(class_values)) + 1, 128)
    label_cases = "\n".join(
        f'    case {code}: return "{label}";' for code, label in labels.items()
    )
    tree_calls = "\n".join(f"  votes[tree_{i}(x)]++;" for i in range(len(model.estimators_)))

    c_text = f"""#include "weather_model.h"

{chr(10).join(tree_functions)}

int WeatherModel_Predict(const WeatherFeatures *x)
{{
  unsigned char votes[{votes_size}] = {{0}};
  int best_code = {int(class_values[0])};
  unsigned char best_votes = 0;

{tree_calls}

"""
    for code in class_values:
        c_text += f"  if (votes[{int(code)}] > best_votes) {{ best_votes = votes[{int(code)}]; best_code = {int(code)}; }}\n"
    c_text += """  return best_code;
}

const char *WeatherModel_Label(int weather_code)
{
  switch (weather_code)
  {
"""
    c_text += label_cases
    c_text += """
    default: return "unknown";
  }
}
"""

    out_h.write_text(h_text, encoding="utf-8")
    out_c.write_text(c_text, encoding="utf-8")

    return {
        "classes": class_values.tolist(),
        "labels": labels,
        "n_estimators": len(model.estimators_),
        "max_depth": max(est.tree_.max_depth for est in model.estimators_),
    }


def main():
    parser = argparse.ArgumentParser(description="Train and export a tiny weather random forest.")
    parser.add_argument("--input", default="tools/weather_history.xlsx")
    parser.add_argument("--model", default="models/weather_rf.joblib")
    parser.add_argument("--out-c", default="Core/Src/weather_model.c")
    parser.add_argument("--out-h", default="Core/Inc/weather_model.h")
    parser.add_argument("--meta", default="models/weather_model_meta.json")
    parser.add_argument("--target-mode", choices=("grouped", "wmo"), default="grouped")
    args = parser.parse_args()

    df = load_dataset(args.input, args.target_mode)
    model = train_model(df)

    Path(args.model).parent.mkdir(parents=True, exist_ok=True)
    joblib.dump(model, args.model)
    meta = export_c(model, args.out_c, args.out_h, args.target_mode)
    meta["target_mode"] = args.target_mode
    Path(args.meta).parent.mkdir(parents=True, exist_ok=True)
    Path(args.meta).write_text(json.dumps(meta, indent=2, ensure_ascii=False), encoding="utf-8")

    print(f"saved python model: {args.model}")
    print(f"exported C: {args.out_c}")
    print(f"exported H: {args.out_h}")
    print(f"saved metadata: {args.meta}")


if __name__ == "__main__":
    main()
