#!/usr/bin/env python3
"""Aggregate benchmark CSV files and draw two SVG charts.

The script uses only the Python standard library. Every plotted point is a
median of the raw per-repeat measurements from measurements.csv; no values are
hard-coded or smoothed.
"""

import csv
import html
import math
import re
import statistics
from collections import defaultdict
from pathlib import Path

BASE_DIR = Path(__file__).resolve().parent
RESULTS_DIR = BASE_DIR / "results"
HEADER_FILE = BASE_DIR.parent / "include" / "QuickSort.hpp"
MEASUREMENTS_CSV = RESULTS_DIR / "measurements.csv"
THRESHOLD_SCAN_CSV = RESULTS_DIR / "threshold_scan.csv"
SUMMARY_CSV = RESULTS_DIR / "summary.csv"
THRESHOLD_SUMMARY_CSV = RESULTS_DIR / "threshold_summary.csv"
THRESHOLD_TOTALS_CSV = RESULTS_DIR / "threshold_totals.csv"

SCENARIO_ORDER = ["random", "sorted", "reverse", "duplicates"]
TYPE_ORDER = ["int", "string"]


def read_rows(path):
    with path.open(newline="", encoding="utf-8") as stream:
        return list(csv.DictReader(stream))


def median_map(rows, key_fields, value_field):
    groups = defaultdict(list)
    for row in rows:
        key = tuple(row[field] for field in key_fields)
        groups[key].append(int(row[value_field]))
    return {key: statistics.median(values) for key, values in groups.items()}


def read_threshold():
    source = HEADER_FILE.read_text(encoding="utf-8")
    match = re.search(r"kInsertionSortThreshold\s*=\s*(\d+)", source)
    if match is None:
        raise RuntimeError("Threshold constant was not found in QuickSort.hpp")
    return int(match.group(1))


def write_summaries(measurement_rows, threshold_rows):
    measurements = median_map(
        measurement_rows,
        ("data_type", "scenario", "algorithm", "size"),
        "time_ns",
    )

    with SUMMARY_CSV.open("w", newline="", encoding="utf-8") as stream:
        writer = csv.writer(stream)
        writer.writerow(
            [
                "data_type",
                "scenario",
                "size",
                "quicksort_median_ns",
                "insertion_median_ns",
                "insertion_over_quicksort",
            ]
        )
        for data_type in TYPE_ORDER:
            for scenario in SCENARIO_ORDER:
                sizes = sorted(
                    {
                        int(key[3])
                        for key in measurements
                        if key[0] == data_type and key[1] == scenario
                    }
                )
                for size in sizes:
                    quick = measurements[(data_type, scenario, "quicksort", str(size))]
                    insertion = measurements[
                        (data_type, scenario, "insertion", str(size))
                    ]
                    writer.writerow(
                        [
                            data_type,
                            scenario,
                            size,
                            int(quick),
                            int(insertion),
                            f"{insertion / quick:.3f}",
                        ]
                    )

    threshold_medians = median_map(
        threshold_rows,
        ("data_type", "scenario", "threshold", "size"),
        "time_ns",
    )

    with THRESHOLD_SUMMARY_CSV.open("w", newline="", encoding="utf-8") as stream:
        writer = csv.writer(stream)
        writer.writerow(
            ["data_type", "scenario", "threshold", "size", "median_ns"]
        )
        for data_type in TYPE_ORDER:
            for scenario in SCENARIO_ORDER:
                thresholds = sorted(
                    {
                        int(key[2])
                        for key in threshold_medians
                        if key[0] == data_type and key[1] == scenario
                    }
                )
                for threshold in thresholds:
                    sizes = sorted(
                        {
                            int(key[3])
                            for key in threshold_medians
                            if key[0] == data_type
                            and key[1] == scenario
                            and int(key[2]) == threshold
                        }
                    )
                    for size in sizes:
                        writer.writerow(
                            [
                                data_type,
                                scenario,
                                threshold,
                                size,
                                int(
                                    threshold_medians[
                                        (data_type, scenario, str(threshold), str(size))
                                    ]
                                ),
                            ]
                        )

    with THRESHOLD_TOTALS_CSV.open("w", newline="", encoding="utf-8") as stream:
        writer = csv.writer(stream)
        writer.writerow(
            [
                "data_type",
                "scenario",
                "threshold",
                "sum_median_ns",
                "measurements",
                "min_size",
                "max_size",
            ]
        )
        for data_type in TYPE_ORDER:
            for scenario in SCENARIO_ORDER:
                thresholds = sorted(
                    {
                        int(key[2])
                        for key in threshold_medians
                        if key[0] == data_type and key[1] == scenario
                    }
                )
                for threshold in thresholds:
                    values = [
                        (int(key[3]), value)
                        for key, value in threshold_medians.items()
                        if key[0] == data_type
                        and key[1] == scenario
                        and int(key[2]) == threshold
                    ]
                    values.sort()
                    writer.writerow(
                        [
                            data_type,
                            scenario,
                            threshold,
                            int(sum(value for _, value in values)),
                            len(values),
                            values[0][0],
                            values[-1][0],
                        ]
                    )

    return measurements, threshold_medians


def text(x, y, value, size=14, anchor="start", fill="#1f2937", weight="400"):
    return (
        f'<text x="{x:.1f}" y="{y:.1f}" font-family="DejaVu Sans, Arial, sans-serif" '
        f'font-size="{size}" text-anchor="{anchor}" fill="{fill}" '
        f'font-weight="{weight}">{html.escape(value)}</text>'
    )


def nice_step(maximum, target_ticks=8):
    if maximum <= 0:
        return 1.0
    raw = maximum / target_ticks
    exponent = math.floor(math.log10(raw))
    fraction = raw / (10**exponent)
    if fraction <= 1:
        nice = 1
    elif fraction <= 2:
        nice = 2
    elif fraction <= 5:
        nice = 5
    else:
        nice = 10
    return nice * (10**exponent)


def leader_status(quick, insertion):
    if insertion < quick:
        return 1
    if quick < insertion:
        return -1
    return 0


def find_crossing(sizes, quick, insertion):
    """Return the measured interval where the faster algorithm changes.

    Raw median signs are used; tiny oscillations between adjacent sizes are not
    smoothed away. If the leader changes more than once, the shaded zone spans
    from the first to the last measured change.
    """
    statuses = [leader_status(q, i) for q, i in zip(quick, insertion)]
    intervals = []
    previous_leader = None
    previous_size = None
    for size, status in zip(sizes, statuses):
        if status == 0:
            continue
        if previous_leader is not None and status != previous_leader:
            intervals.append((previous_size, size))
        previous_leader = status
        previous_size = size
    if not intervals:
        return None
    return min(start for start, _ in intervals), max(end for _, end in intervals)


def build_chart(data_type, measurements, threshold):
    sizes = sorted(
        {
            int(key[3])
            for key in measurements
            if key[0] == data_type and key[1] == "random"
        }
    )
    quick = [
        measurements[(data_type, "random", "quicksort", str(size))] / 1000.0
        for size in sizes
    ]
    insertion = [
        measurements[(data_type, "random", "insertion", str(size))] / 1000.0
        for size in sizes
    ]

    title_type = "int" if data_type == "int" else "std::string"
    title = f"QuickSort и Insertion Sort: случайные {title_type}"
    subtitle = (
        "Медиана по 5 наборам × 11 повторов; только время сортировки; "
        "Release, -O3"
    )

    width, height = 1280, 720
    left, right, top, bottom = 105, 315, 110, 90
    plot_width = width - left - right
    plot_height = height - top - bottom

    x_min, x_max = 0, max(sizes)
    y_max = math.ceil(max(max(quick), max(insertion)) * 1.08)
    step_y = nice_step(y_max)
    y_max = math.ceil(y_max / step_y) * step_y

    def sx(value):
        return left + (value - x_min) / (x_max - x_min) * plot_width

    def sy(value):
        return top + plot_height - value / y_max * plot_height

    parts = [
        '<?xml version="1.0" encoding="UTF-8"?>',
        f'<svg xmlns="http://www.w3.org/2000/svg" width="{width}" height="{height}" '
        f'viewBox="0 0 {width} {height}">',
        '<rect width="100%" height="100%" fill="#ffffff"/>',
        text(width / 2, 38, title, 24, "middle", weight="700"),
        text(width / 2, 65, subtitle, 14, "middle", "#4b5563"),
    ]

    crossing = find_crossing(sizes, quick, insertion)
    if crossing is not None:
        region_left = sx(crossing[0])
        region_right = sx(crossing[1])
        parts.append(
            f'<rect x="{region_left:.1f}" y="{top}" width="{max(4.0, region_right - region_left):.1f}" '
            f'height="{plot_height}" fill="#f59e0b" fill-opacity="0.18"/>'
        )

    y_tick = 0.0
    while y_tick <= y_max + 1e-9:
        y = sy(y_tick)
        parts.append(
            f'<line x1="{left}" y1="{y:.1f}" x2="{left + plot_width}" y2="{y:.1f}" '
            'stroke="#d1d5db" stroke-width="1"/>'
        )
        parts.append(
            text(left - 14, y + 5, f"{y_tick:g}", 13, "end", "#4b5563")
        )
        y_tick += step_y

    for tick in range(0, int(x_max) + 1, 10):
        x = sx(tick)
        parts.append(
            f'<line x1="{x:.1f}" y1="{top}" x2="{x:.1f}" y2="{top + plot_height}" '
            'stroke="#e5e7eb" stroke-width="1"/>'
        )
        parts.append(text(x, top + plot_height + 25, str(tick), 13, "middle", "#4b5563"))

    parts.append(
        f'<line x1="{left}" y1="{top + plot_height}" x2="{left + plot_width}" '
        f'y2="{top + plot_height}" stroke="#111827" stroke-width="2"/>'
    )
    parts.append(
        f'<line x1="{left}" y1="{top}" x2="{left}" y2="{top + plot_height}" '
        'stroke="#111827" stroke-width="2"/>'
    )

    parts.append(
        text(left + plot_width / 2, height - 29, "Размер массива, элементов", 16, "middle")
    )
    parts.append(
        f'<text x="25" y="{top + plot_height / 2:.1f}" font-family="DejaVu Sans, Arial, sans-serif" '
        f'font-size="16" text-anchor="middle" fill="#1f2937" '
        f'transform="rotate(-90 25 {top + plot_height / 2:.1f})">Время сортировки, мкс</text>'
    )

    for series, color in ((quick, "#2563eb"), (insertion, "#dc2626")):
        points = " ".join(
            f"{sx(size):.1f},{sy(value):.1f}" for size, value in zip(sizes, series)
        )
        parts.append(
            f'<polyline points="{points}" fill="none" stroke="{color}" stroke-width="2.6"/>'
        )
        for size, value in zip(sizes, series):
            parts.append(
                f'<circle cx="{sx(size):.1f}" cy="{sy(value):.1f}" r="3.5" fill="{color}"/>'
            )

    threshold_x = sx(threshold)
    parts.append(
        f'<line x1="{threshold_x:.1f}" y1="{top}" x2="{threshold_x:.1f}" '
        f'y2="{top + plot_height}" stroke="#7c3aed" stroke-width="2.5" stroke-dasharray="8 6"/>'
    )
    parts.append(
        text(
            threshold_x,
            top - 12,
            f"Порог гибрида = {threshold}",
            14,
            "middle",
            "#5b21b6",
            "700",
        )
    )

    if crossing is not None:
        label_x = (sx(crossing[0]) + sx(crossing[1])) / 2
        parts.append(
            f'<text x="{label_x:.1f}" y="{top + 28}" font-family="DejaVu Sans, Arial, sans-serif" '
            f'font-size="14" text-anchor="middle" fill="#92400e" font-weight="700" '
            f'paint-order="stroke" stroke="#ffffff" stroke-width="4">'
            f"Зона пересечения: {crossing[0]}–{crossing[1]}</text>"
        )

    legend_x, legend_y = left + plot_width + 28, top + 20
    parts.append(
        f'<rect x="{legend_x - 12}" y="{legend_y - 8}" width="270" height="96" rx="8" '
        'fill="#ffffff" stroke="#d1d5db"/>'
    )
    parts.append(
        f'<line x1="{legend_x}" y1="{legend_y + 10}" x2="{legend_x + 34}" '
        f'y2="{legend_y + 10}" stroke="#2563eb" stroke-width="3"/>'
    )
    parts.append(text(legend_x + 45, legend_y + 15, "QuickSort (медиана трёх)", 14))
    parts.append(
        f'<line x1="{legend_x}" y1="{legend_y + 40}" x2="{legend_x + 34}" '
        f'y2="{legend_y + 40}" stroke="#dc2626" stroke-width="3"/>'
    )
    parts.append(text(legend_x + 45, legend_y + 45, "Insertion Sort", 14))
    parts.append(
        f'<line x1="{legend_x}" y1="{legend_y + 70}" x2="{legend_x + 34}" '
        f'y2="{legend_y + 70}" stroke="#7c3aed" stroke-width="2.5" stroke-dasharray="8 6"/>'
    )
    parts.append(text(legend_x + 45, legend_y + 75, f"Порог = {threshold}", 14))

    parts.append(
        text(
            left + 12,
            height - 8,
            "Точки — измеренные медианы; линии только соединяют соседние размеры, без сглаживания.",
            12,
            "start",
            "#6b7280",
        )
    )
    parts.append("</svg>")

    output = RESULTS_DIR / f"comparison_{data_type}.svg"
    output.write_text("\n".join(parts) + "\n", encoding="utf-8")
    return output, crossing


def main():
    measurement_rows = read_rows(MEASUREMENTS_CSV)
    threshold_rows = read_rows(THRESHOLD_SCAN_CSV)
    threshold = read_threshold()
    measurements, _ = write_summaries(measurement_rows, threshold_rows)

    outputs = []
    for data_type in TYPE_ORDER:
        if not any(key[0] == data_type for key in measurements):
            continue
        output, crossing = build_chart(data_type, measurements, threshold)
        outputs.append((output, crossing))

    print(f"Wrote {SUMMARY_CSV}, {THRESHOLD_SUMMARY_CSV}, {THRESHOLD_TOTALS_CSV}")
    for output, crossing in outputs:
        crossing_text = "no measured crossing" if crossing is None else f"crossing {crossing[0]}-{crossing[1]}"
        print(f"Wrote {output} ({crossing_text})")


if __name__ == "__main__":
    main()
