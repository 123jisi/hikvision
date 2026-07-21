#!/usr/bin/env python3
"""Compute reproducible, non-alarm thermography quality metrics."""

from __future__ import annotations

import argparse
import csv
import html
import json
import math
import statistics
import time
from pathlib import Path

from tseq import Reader, locate_tseq, roi_bounds, valid_roi_values


def linear_slope(xs, ys):
    if len(xs) < 2:
        return 0.0
    xm = statistics.fmean(xs)
    ym = statistics.fmean(ys)
    denominator = sum((x - xm) ** 2 for x in xs)
    if denominator == 0:
        return 0.0
    return sum((x - xm) * (y - ym) for x, y in zip(xs, ys)) / denominator


def main() -> int:
    parser = argparse.ArgumentParser(description="Analyze a captured thermal test session")
    parser.add_argument("session", help="session directory or temperature.tseq")
    parser.add_argument("--roi", help="x,y,width,height; default is full frame")
    parser.add_argument("--reference-temp", type=float, help="known target temperature in Celsius")
    parser.add_argument("--sample-step", type=int, default=1, help="analyze every Nth frame")
    parser.add_argument("--name", help="analysis run directory name")
    parser.add_argument("--no-crc", action="store_true", help="skip payload CRC verification")
    args = parser.parse_args()
    if args.sample_step < 1:
        parser.error("--sample-step must be positive")

    tseq_path = locate_tseq(args.session)
    session = tseq_path.parent.parent
    run_name = args.name or time.strftime("run_%Y%m%d_%H%M%S")
    output = session / "analysis" / run_name
    output.mkdir(parents=True, exist_ok=False)

    with Reader(tseq_path, verify_crc=not args.no_crc) as reader:
        info = reader.info
        roi = roi_bounds(args.roi, info.width, info.height) if args.roi else (0, 0, info.width, info.height)
        rows = []
        frame_means = []
        frame_spatial_std = []
        timestamps = []
        global_min = math.inf
        global_max = -math.inf
        source_gap_flags = 0
        first_monotonic_ns = reader.read_frame(0).meta.host_monotonic_ns

        for index in range(0, info.frame_count, args.sample_step):
            frame = reader.read_frame(index)
            values = list(valid_roi_values(frame, info.width, roi))
            if not values:
                continue
            mean = statistics.fmean(values)
            spatial_std = statistics.pstdev(values) if len(values) > 1 else 0.0
            minimum = min(values)
            maximum = max(values)
            global_min = min(global_min, minimum)
            global_max = max(global_max, maximum)
            seconds = (frame.meta.host_monotonic_ns - first_monotonic_ns) / 1e9
            timestamps.append(seconds)
            frame_means.append(mean)
            frame_spatial_std.append(spatial_std)
            if frame.meta.flags & 2:
                source_gap_flags += 1
            rows.append({
                "frame_index": index,
                "time_seconds": seconds,
                "roi_min_c": minimum,
                "roi_max_c": maximum,
                "roi_mean_c": mean,
                "roi_spatial_std_c": spatial_std,
            })

    if not rows:
        raise SystemExit("no valid temperature samples in selected ROI")
    duration = timestamps[-1] - timestamps[0] if len(timestamps) > 1 else 0.0
    measured_fps = (len(rows) - 1) * args.sample_step / duration if duration > 0 else 0.0
    metrics = {
        "schema": "thermal-analysis/v1",
        "source": str(tseq_path),
        "width": info.width,
        "height": info.height,
        "stored_frame_count": info.frame_count,
        "analyzed_frame_count": len(rows),
        "sample_step": args.sample_step,
        "roi": {"x": roi[0], "y": roi[1], "width": roi[2], "height": roi[3]},
        "duration_seconds": duration,
        "measured_fps": measured_fps,
        "source_gap_flagged_frames": source_gap_flags,
        "temperature": {
            "minimum_c": global_min,
            "maximum_c": global_max,
            "mean_of_roi_means_c": statistics.fmean(frame_means),
            "temporal_noise_of_roi_mean_c": statistics.pstdev(frame_means) if len(frame_means) > 1 else 0.0,
            "mean_spatial_nonuniformity_c": statistics.fmean(frame_spatial_std),
            "drift_c_per_minute": linear_slope(timestamps, frame_means) * 60.0,
        },
    }
    if args.reference_temp is not None:
        errors = [value - args.reference_temp for value in frame_means]
        metrics["reference"] = {
            "temperature_c": args.reference_temp,
            "bias_c": statistics.fmean(errors),
            "mae_c": statistics.fmean(abs(error) for error in errors),
            "rmse_c": math.sqrt(statistics.fmean(error * error for error in errors)),
            "maximum_absolute_error_c": max(abs(error) for error in errors),
        }

    config = {
        "session": str(session),
        "roi": list(roi),
        "reference_temperature_c": args.reference_temp,
        "sample_step": args.sample_step,
        "crc_verified": not args.no_crc,
    }
    (output / "config.json").write_text(json.dumps(config, ensure_ascii=False, indent=2) + "\n", encoding="utf-8")
    (output / "metrics.json").write_text(json.dumps(metrics, ensure_ascii=False, indent=2) + "\n", encoding="utf-8")
    with (output / "frame_metrics.csv").open("w", newline="", encoding="utf-8") as stream:
        writer = csv.DictWriter(stream, fieldnames=rows[0].keys())
        writer.writeheader()
        writer.writerows(rows)
    flat_rows = []
    def flatten(prefix, value):
        if isinstance(value, dict):
            for key, child in value.items():
                flatten(f"{prefix}.{key}" if prefix else key, child)
        elif isinstance(value, (str, int, float, bool)) or value is None:
            flat_rows.append((prefix, value))
    flatten("", metrics)
    report = ["<!doctype html><meta charset='utf-8'><title>Thermal analysis</title>",
              "<style>body{font:14px sans-serif;max-width:1100px;margin:30px auto}table{border-collapse:collapse}th,td{border:1px solid #aaa;padding:5px;text-align:left}th{background:#eee}</style>",
              "<h1>Thermal analysis</h1><table><tr><th>Metric</th><th>Value</th></tr>"]
    report.extend(f"<tr><td>{html.escape(key)}</td><td>{html.escape(str(value))}</td></tr>"
                  for key, value in flat_rows)
    report.append("</table><p>Per-frame data: <a href='frame_metrics.csv'>frame_metrics.csv</a></p>")
    (output / "report.html").write_text("".join(report), encoding="utf-8")
    print(json.dumps(metrics, ensure_ascii=False, indent=2))
    print(f"Analysis written to {output}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
