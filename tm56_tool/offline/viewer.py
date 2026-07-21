#!/usr/bin/env python3
"""Dependency-free Tk viewer for standard thermal test sessions."""

from __future__ import annotations

import argparse
import math
import statistics
import tkinter as tk
from tkinter import ttk

from tseq import Reader, locate_tseq, valid_roi_values


def color_lut():
    stops = [
        (0.00, (0, 0, 40)),
        (0.20, (20, 20, 180)),
        (0.40, (0, 190, 255)),
        (0.60, (50, 240, 80)),
        (0.78, (255, 230, 0)),
        (1.00, (255, 20, 0)),
    ]
    lut = []
    for i in range(256):
        p = i / 255.0
        for j in range(len(stops) - 1):
            p0, c0 = stops[j]
            p1, c1 = stops[j + 1]
            if p <= p1:
                f = (p - p0) / (p1 - p0)
                lut.append(tuple(round(a + (b - a) * f) for a, b in zip(c0, c1)))
                break
    return lut


LUT = color_lut()


class Viewer:
    def __init__(self, root: tk.Tk, reader: Reader):
        self.root = root
        self.reader = reader
        self.info = reader.info
        self.frame_index = 0
        self.playing = False
        self.photo = None
        self.roi_start = None
        self.roi = None
        self.roi_item = None
        root.title(f"Thermal session viewer - {reader.path}")

        toolbar = ttk.Frame(root, padding=4)
        toolbar.pack(fill=tk.X)
        self.play_button = ttk.Button(toolbar, text="播放", command=self.toggle_play)
        self.play_button.pack(side=tk.LEFT)
        ttk.Button(toolbar, text="上一帧", command=lambda: self.set_frame(self.frame_index - 1)).pack(side=tk.LEFT)
        ttk.Button(toolbar, text="下一帧", command=lambda: self.set_frame(self.frame_index + 1)).pack(side=tk.LEFT)
        ttk.Label(toolbar, text="  色标最小℃").pack(side=tk.LEFT)
        self.min_var = tk.StringVar(value="20")
        ttk.Entry(toolbar, textvariable=self.min_var, width=7).pack(side=tk.LEFT)
        ttk.Label(toolbar, text="最大℃").pack(side=tk.LEFT)
        self.max_var = tk.StringVar(value="100")
        ttk.Entry(toolbar, textvariable=self.max_var, width=7).pack(side=tk.LEFT)
        self.auto_var = tk.BooleanVar(value=True)
        ttk.Checkbutton(toolbar, text="逐帧自动色标", variable=self.auto_var, command=self.render).pack(side=tk.LEFT)
        ttk.Button(toolbar, text="清除ROI", command=self.clear_roi).pack(side=tk.LEFT)
        ttk.Button(toolbar, text="ROI温度曲线", command=self.show_roi_curve).pack(side=tk.LEFT)

        self.canvas = tk.Canvas(root, width=self.info.width, height=self.info.height, highlightthickness=0)
        self.canvas.pack()
        self.canvas.bind("<ButtonPress-1>", self.mouse_down)
        self.canvas.bind("<B1-Motion>", self.mouse_move)
        self.canvas.bind("<ButtonRelease-1>", self.mouse_up)
        self.canvas.bind("<Motion>", self.mouse_probe)

        self.slider = ttk.Scale(root, from_=0, to=max(0, self.info.frame_count - 1),
                                orient=tk.HORIZONTAL, command=self.slider_changed)
        self.slider.pack(fill=tk.X, padx=4)
        self.status = tk.StringVar()
        ttk.Label(root, textvariable=self.status, padding=4).pack(fill=tk.X)
        self.render()

    def current_frame(self):
        return self.reader.read_frame(self.frame_index)

    def set_frame(self, index):
        self.frame_index = min(max(0, int(index)), self.info.frame_count - 1)
        self.slider.set(self.frame_index)
        self.render()

    def slider_changed(self, value):
        index = int(float(value))
        if index != self.frame_index:
            self.frame_index = index
            self.render()

    def toggle_play(self):
        self.playing = not self.playing
        self.play_button.configure(text="暂停" if self.playing else "播放")
        if self.playing:
            self.play_tick()

    def play_tick(self):
        if not self.playing:
            return
        if self.frame_index + 1 >= self.info.frame_count:
            self.playing = False
            self.play_button.configure(text="播放")
            return
        self.set_frame(self.frame_index + 1)
        delay = 33
        if self.frame_index > 0:
            current = self.reader.read_frame(self.frame_index).meta.host_monotonic_ns
            previous = self.reader.read_frame(self.frame_index - 1).meta.host_monotonic_ns
            delay = min(500, max(1, int((current - previous) / 1_000_000)))
        self.root.after(delay, self.play_tick)

    def render(self):
        frame = self.current_frame()
        valid = [v for v in frame.values if v != frame.invalid_value]
        if not valid:
            return
        if self.auto_var.get():
            lo, hi = min(valid) * frame.unit_celsius, max(valid) * frame.unit_celsius
            self.min_var.set(f"{lo:.1f}")
            self.max_var.set(f"{hi:.1f}")
        else:
            try:
                lo, hi = float(self.min_var.get()), float(self.max_var.get())
            except ValueError:
                return
        if hi <= lo:
            hi = lo + 0.1
        rgb = bytearray(self.info.width * self.info.height * 3)
        scale = 255.0 / (hi - lo)
        for i, stored in enumerate(frame.values):
            if stored == frame.invalid_value:
                color = (255, 0, 255)
            else:
                idx = max(0, min(255, int((stored * frame.unit_celsius - lo) * scale)))
                color = LUT[idx]
            rgb[i * 3:i * 3 + 3] = bytes(color)
        ppm = f"P6\n{self.info.width} {self.info.height}\n255\n".encode("ascii") + rgb
        self.photo = tk.PhotoImage(data=ppm, format="PPM")
        self.canvas.delete("thermal")
        self.canvas.create_image(0, 0, image=self.photo, anchor=tk.NW, tags="thermal")
        self.canvas.tag_lower("thermal")
        self.update_status()

    def update_status(self, probe=None):
        frame = self.current_frame()
        text = f"帧 {self.frame_index + 1}/{self.info.frame_count}  源帧号 {frame.meta.source_frame_number}"
        if probe:
            x, y = probe
            value = frame.celsius_at(x, y, self.info.width)
            text += f"  点({x},{y})={value:.1f}℃" if value is not None else "  无效温度"
        if self.roi:
            values = list(valid_roi_values(frame, self.info.width, self.roi))
            if values:
                text += (f"  ROI={self.roi}  最低={min(values):.1f}℃  最高={max(values):.1f}℃"
                         f"  平均={statistics.fmean(values):.1f}℃  标准差={statistics.pstdev(values):.2f}℃")
        self.status.set(text)

    def mouse_probe(self, event):
        if 0 <= event.x < self.info.width and 0 <= event.y < self.info.height:
            self.update_status((event.x, event.y))

    def mouse_down(self, event):
        self.roi_start = (max(0, min(self.info.width - 1, event.x)),
                          max(0, min(self.info.height - 1, event.y)))

    def mouse_move(self, event):
        if not self.roi_start:
            return
        x0, y0 = self.roi_start
        x1 = max(0, min(self.info.width - 1, event.x))
        y1 = max(0, min(self.info.height - 1, event.y))
        if self.roi_item:
            self.canvas.delete(self.roi_item)
        self.roi_item = self.canvas.create_rectangle(x0, y0, x1, y1, outline="white", width=2)

    def mouse_up(self, event):
        if not self.roi_start:
            return
        x0, y0 = self.roi_start
        x1 = max(0, min(self.info.width - 1, event.x))
        y1 = max(0, min(self.info.height - 1, event.y))
        left, right = sorted((x0, x1))
        top, bottom = sorted((y0, y1))
        self.roi = (left, top, right - left + 1, bottom - top + 1)
        self.roi_start = None
        self.update_status()

    def clear_roi(self):
        self.roi = None
        if self.roi_item:
            self.canvas.delete(self.roi_item)
            self.roi_item = None
        self.update_status()

    def show_roi_curve(self):
        roi = self.roi or (0, 0, self.info.width, self.info.height)
        count = self.info.frame_count
        step = max(1, math.ceil(count / 500))
        points = []
        first_ns = self.reader.read_frame(0).meta.host_monotonic_ns
        self.root.configure(cursor="watch")
        self.root.update_idletasks()
        try:
            for index in range(0, count, step):
                frame = self.reader.read_frame(index)
                values = list(valid_roi_values(frame, self.info.width, roi))
                if values:
                    seconds = (frame.meta.host_monotonic_ns - first_ns) / 1e9
                    points.append((seconds, min(values), statistics.fmean(values), max(values)))
        finally:
            self.root.configure(cursor="")
        if not points:
            return
        window = tk.Toplevel(self.root)
        window.title(f"ROI温度曲线 {roi}（每{step}帧采样）")
        width, height, margin = 900, 360, 45
        chart = tk.Canvas(window, width=width, height=height, background="white")
        chart.pack()
        xmin, xmax = points[0][0], points[-1][0]
        ymin = min(p[1] for p in points)
        ymax = max(p[3] for p in points)
        if xmax <= xmin:
            xmax = xmin + 1
        if ymax <= ymin:
            ymax = ymin + 0.1
        def xy(t, value):
            x = margin + (t - xmin) / (xmax - xmin) * (width - margin * 2)
            y = height - margin - (value - ymin) / (ymax - ymin) * (height - margin * 2)
            return x, y
        chart.create_line(margin, margin, margin, height - margin, width=2)
        chart.create_line(margin, height - margin, width - margin, height - margin, width=2)
        chart.create_text(margin, 15, text=f"{ymax:.1f}℃", anchor=tk.W)
        chart.create_text(margin, height - 15, text=f"{ymin:.1f}℃", anchor=tk.W)
        chart.create_text(width - margin, height - 15, text=f"{xmax:.1f}s", anchor=tk.E)
        for column, color, label in ((1, "#3478c8", "最低"), (2, "#22a060", "平均"), (3, "#d43b32", "最高")):
            coords = []
            for point in points:
                coords.extend(xy(point[0], point[column]))
            chart.create_line(*coords, fill=color, width=2)
            chart.create_text(width - margin - (3 - column) * 65, 15, text=label, fill=color)


def main():
    parser = argparse.ArgumentParser(description="View a standard thermal test session")
    parser.add_argument("session", help="session directory or temperature.tseq")
    parser.add_argument("--no-crc", action="store_true")
    args = parser.parse_args()
    reader = Reader(locate_tseq(args.session), verify_crc=not args.no_crc)
    root = tk.Tk()
    Viewer(root, reader)
    try:
        root.mainloop()
    finally:
        reader.close()


if __name__ == "__main__":
    main()
