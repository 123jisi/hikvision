#!/usr/bin/env python3
"""Create a simple comparable table from independent analysis runs."""

from __future__ import annotations

import argparse
import csv
import html
import json
from pathlib import Path


def flatten(prefix, value, output):
    if isinstance(value, dict):
        for key, child in value.items():
            flatten(f"{prefix}.{key}" if prefix else key, child, output)
    elif isinstance(value, (str, int, float, bool)) or value is None:
        output[prefix] = value


def main():
    parser = argparse.ArgumentParser(description="Compare metrics.json files")
    parser.add_argument("metrics", nargs="+", help="analysis metrics.json files")
    parser.add_argument("--output", default="comparison", help="output path prefix")
    args = parser.parse_args()
    rows = []
    for filename in args.metrics:
        path = Path(filename)
        data = json.loads(path.read_text(encoding="utf-8"))
        row = {"analysis": str(path)}
        flatten("", data, row)
        rows.append(row)
    columns = ["analysis"] + sorted(set().union(*(row.keys() for row in rows)) - {"analysis"})
    prefix = Path(args.output)
    with prefix.with_suffix(".csv").open("w", newline="", encoding="utf-8") as stream:
        writer = csv.DictWriter(stream, fieldnames=columns)
        writer.writeheader()
        writer.writerows(rows)
    table = ["<!doctype html><meta charset='utf-8'><title>Thermal comparison</title>",
             "<style>table{border-collapse:collapse;font:14px sans-serif}th,td{border:1px solid #aaa;padding:5px}th{background:#eee}</style>",
             "<h1>Thermal session comparison</h1><table><thead><tr>"]
    table.extend(f"<th>{html.escape(column)}</th>" for column in columns)
    table.append("</tr></thead><tbody>")
    for row in rows:
        table.append("<tr>")
        table.extend(f"<td>{html.escape(str(row.get(column, '')))}</td>" for column in columns)
        table.append("</tr>")
    table.append("</tbody></table>")
    prefix.with_suffix(".html").write_text("".join(table), encoding="utf-8")
    print(f"Wrote {prefix.with_suffix('.csv')} and {prefix.with_suffix('.html')}")


if __name__ == "__main__":
    main()
