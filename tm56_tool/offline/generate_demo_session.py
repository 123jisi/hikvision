#!/usr/bin/env python3
"""Generate a small deterministic session for testing the offline tools."""

from __future__ import annotations

import argparse
import array
import json
import math
import struct
import time
import zlib
from pathlib import Path

from tseq import FILE_HEADER, FILE_MAGIC, FRAME_HEADER, FRAME_MAGIC


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("output")
    parser.add_argument("--frames", type=int, default=90)
    parser.add_argument("--width", type=int, default=160)
    parser.add_argument("--height", type=int, default=120)
    args = parser.parse_args()
    session = Path(args.output)
    capture = session / "capture"
    (session / "annotations").mkdir(parents=True, exist_ok=True)
    (session / "analysis").mkdir(parents=True, exist_ok=True)
    capture.mkdir(parents=True, exist_ok=True)
    created = time.time_ns()
    with (capture / "temperature.tseq").open("wb") as stream:
        stream.write(FILE_HEADER.pack(FILE_MAGIC, FILE_HEADER.size, 1, args.width, args.height,
                                      100, -32768, created, b""))
        for frame_index in range(args.frames):
            values = array.array("h")
            hot_x = int(args.width * (0.2 + 0.6 * frame_index / max(1, args.frames - 1)))
            hot_y = args.height // 2
            for y in range(args.height):
                for x in range(args.width):
                    distance2 = (x - hot_x) ** 2 + (y - hot_y) ** 2
                    temp = 24.0 + 42.0 * math.exp(-distance2 / 180.0) + 0.02 * frame_index
                    values.append(round(temp * 10))
            payload = values.tobytes()
            mono = frame_index * 33_333_333
            stream.write(FRAME_HEADER.pack(FRAME_MAGIC, FRAME_HEADER.size, 1, len(payload),
                                           frame_index, mono, created + mono, frame_index,
                                           frame_index * 33, zlib.crc32(payload) & 0xFFFFFFFF, 0))
            stream.write(payload)
    manifest = {
        "schema": "thermal-test-session/v1",
        "state": "complete",
        "device": {"vendor": "synthetic", "model": "moving-hotspot"},
        "stream": {"sensor_width": args.width, "sensor_height": args.height, "requested_fps": 30},
        "statistics": {"frames_written": args.frames},
    }
    (capture / "manifest.json").write_text(json.dumps(manifest, indent=2) + "\n", encoding="utf-8")
    print(f"Generated {session}")


if __name__ == "__main__":
    main()
