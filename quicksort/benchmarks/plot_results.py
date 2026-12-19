#!/usr/bin/env python3
"""Build summary CSVs and an SVG chart without external packages."""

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
OUTPUT_SVG = RESULTS_DIR / "comparison.svg"

SCENARIO_ORDER = ["random", "sorted", "reverse", "duplicates"]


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


def text(x, y, value, size=14, anchor="start", fill="#1f2937", weight="400"):
    return (
        f'<text x="{x:.1f}" y="{y:.1f}" font-family="DejaVu Sans, Arial, sans-serif" '
        f'font-size="{size}" text-anchor="{anchor}" fill="{fill}" '
        f'font-weight="{weight}">{html.escape(value)}</text>'
    )


def main():
    measurement_rows = read_rows(MEASUREMENTS_CSV)
    threshold_rows = read_rows(THRESHOLD_SCAN_CSV)
    threshold = read_threshold()

    measurements = median_map(
        measurement_rows, ("scenario", "algorithm", "size"), "time_ns"
    )
    scenarios = [s for s in SCENARIO_ORDER if any(k[0] == s for k in measurements)]
    random_sizes = sorted(
        int(key[2]) for key in measurements if key[0] == "random"
    )

    with SUMMARY_CSV.open("w", newline="", encoding="utf-8") as stream:
        writer = csv.writer(stream)
        writer.writerow(
            [
                "scenario",
                "size",
                "quicksort_median_ns",
                "insertion_median_ns",
                "insertion_over_quicksort",
            ]
        )
        for scenario in scenarios:
            for size in sorted(
                {int(key[2]) for key in measurements if key[0] == scenario}
            ):
                quick = measurements[(scenario, "quicksort", str(size))]
                insertion = measurements[(scenario, "insertion", str(size))]
                writer.writerow(
                    [
                        scenario,
                        size,
                        int(quick),
                        int(insertion),
                        f"{insertion / quick:.3f}",
                    ]
                )

    threshold_medians = median_map(
        threshold_rows, ("scenario", "threshold", "size"), "time_ns"
    )
    with THRESHOLD_SUMMARY_CSV.open("w", newline="", encoding="utf-8") as stream:
        writer = csv.writer(stream)
        writer.writerow(["scenario", "threshold", "size", "median_ns"])
        threshold_scenarios = [
            s for s in SCENARIO_ORDER if any(k[0] == s for k in threshold_medians)
        ]
        for scenario in threshold_scenarios:
            for threshold_value in sorted(
                {
                    int(key[1])
                    for key in threshold_medians
                    if key[0] == scenario
                }
            ):
                for size in sorted(
                    {
                        int(key[2])
                        for key in threshold_medians
                        if key[0] == scenario and int(key[1]) == threshold_value
                    }
                ):
                    writer.writerow(
                        [
                            scenario,
                            threshold_value,
                            size,
                            int(
                                threshold_medians[
                                    (scenario, str(threshold_value), str(size))
                                ]
                            ),
                        ]
                    )

    sizes = random_sizes
    quick = [measurements[("random", "quicksort", str(size))] for size in sizes]
    insertion = [measurements[("random", "insertion", str(size))] for size in sizes]

    cross_low = sizes[0]
    cross_high = sizes[-1]
    for index in range(len(sizes) - 1):
        if insertion[index] <= quick[index] and insertion[index + 1] > quick[index + 1]:
            cross_low = sizes[index]
            cross_high = sizes[index + 1]
            break

    dataset_count = len(
        {row["dataset"] for row in measurement_rows if row["scenario"] == "random"}
    )
    repeat_count = len(
        {row["repeat"] for row in measurement_rows if row["scenario"] == "random"}
    )

    width, height = 1200, 720
    left, right, top, bottom = 105, 55, 105, 90
    plot_width = width - left - right
    plot_height = height - top - bottom

    x_min, x_max = 0, max(sizes)
    y_max = max(4000, math.ceil(max(insertion) / 4000) * 4000)

    def sx(value):
        return left + (value - x_min) / (x_max - x_min) * plot_width

    def sy(value):
        return top + plot_height - (value - 0) / (y_max - 0) * plot_height

    parts = [
        '<?xml version="1.0" encoding="UTF-8"?>',
        f'<svg xmlns="http://www.w3.org/2000/svg" width="{width}" height="{height}" '
        f'viewBox="0 0 {width} {height}">',
        '<rect width="100%" height="100%" fill="#ffffff"/>',
        text(
            width / 2,
            38,
            "QuickSort и Insertion Sort: медиана времени сортировки",
            24,
            "middle",
            weight="700",
        ),
        text(
            width / 2,
            64,
            f"Случайные int, -O2, {dataset_count} наборов × {repeat_count} повторов",
            14,
            "middle",
            "#4b5563",
        ),
    ]

    region_left = sx(cross_low)
    region_right = sx(cross_high)
    parts.append(
        f'<rect x="{region_left:.1f}" y="{top}" width="{max(4.0, region_right - region_left):.1f}" '
        f'height="{plot_height}" fill="#f59e0b" fill-opacity="0.15"/>'
    )

    for tick in range(0, y_max + 1, 4000):
        y = sy(tick)
        parts.append(
            f'<line x1="{left}" y1="{y:.1f}" x2="{left + plot_width}" y2="{y:.1f}" '
            'stroke="#d1d5db" stroke-width="1"/>'
        )
        parts.append(text(left - 14, y + 5, f"{tick / 1000:g}", 13, "end", "#4b5563"))
    for tick in range(0, x_max + 1, 64):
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
        f'transform="rotate(-90 25 {top + plot_height / 2:.1f})">Время, мкс</text>'
    )

    for series, color in ((quick, "#2563eb"), (insertion, "#dc2626")):
        points = " ".join(
            f"{sx(size):.1f},{sy(value):.1f}" for size, value in zip(sizes, series)
        )
        parts.append(
            f'<polyline points="{points}" fill="none" stroke="{color}" stroke-width="3"/>'
        )
        for size, value in zip(sizes, series):
            parts.append(
                f'<circle cx="{sx(size):.1f}" cy="{sy(value):.1f}" r="4" fill="{color}"/>'
            )

    threshold_x = sx(threshold)
    parts.append(
        f'<line x1="{threshold_x:.1f}" y1="{top}" x2="{threshold_x:.1f}" '
        f'y2="{top + plot_height}" stroke="#7c3aed" stroke-width="2.5" stroke-dasharray="8 6"/>'
    )
    parts.append(
        text(threshold_x, top - 10, f"Выбранный порог = {threshold}", 14, "middle", "#5b21b6", "700")
    )

    label_x = min(
        max(sx(cross_low) + 8, left + 15),
        left + plot_width - 300,
    )
    parts.append(
        text(
            label_x,
            top + 112,
            f"Область пересечения: {cross_low}–{cross_high}",
            14,
            "start",
            "#92400e",
            "700",
        )
    )

    legend_x, legend_y = left + 22, top + 22
    parts.append(
        f'<rect x="{legend_x - 12}" y="{legend_y - 8}" width="250" height="72" rx="8" '
        'fill="#ffffff" fill-opacity="0.94" stroke="#d1d5db"/>'
    )
    parts.append(
        f'<line x1="{legend_x}" y1="{legend_y + 10}" x2="{legend_x + 34}" '
        'y2="{legend_y + 10}" stroke="#2563eb" stroke-width="3"/>'
    )
    parts.append(text(legend_x + 45, legend_y + 15, "QuickSort (медиана)", 14))
    parts.append(
        f'<line x1="{legend_x}" y1="{legend_y + 38}" x2="{legend_x + 34}" '
        'y2="{legend_y + 38}" stroke="#dc2626" stroke-width="3"/>'
    )
    parts.append(text(legend_x + 45, legend_y + 43, "Insertion Sort (медиана)", 14))

    parts.append("</svg>")
    OUTPUT_SVG.write_text("\n".join(parts) + "\n", encoding="utf-8")
    print(
        f"Wrote {SUMMARY_CSV}, {THRESHOLD_SUMMARY_CSV} and {OUTPUT_SVG}"
    )


if __name__ == "__main__":
    main()
