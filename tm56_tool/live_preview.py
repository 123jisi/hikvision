#!/usr/bin/env python3
"""Open a live TM56 preview window without recording a session."""

from __future__ import annotations

import argparse
import os
import queue
import struct
import subprocess
import sys
import threading
from pathlib import Path


ROOT = Path(__file__).resolve().parent
BACKEND = ROOT / "bin" / "hik_tm56_live"
HEADER = struct.Struct("<4sHHIIihhhhI")


def parse_args() -> argparse.Namespace:
    parser = argparse.ArgumentParser(description="实时预览海康 TM56 感温相机（不录像）")
    parser.add_argument("--serial", help="有多台热成像设备时指定序列号")
    parser.add_argument("--fps", type=float, default=15.0, help="窗口刷新帧率，1-30（默认 15）")
    parser.add_argument("--sdk-lib-dir", help="当前架构 SDK 的 lib 目录，通常无需指定")
    return parser.parse_args()


def ensure_backend() -> None:
    source = ROOT / "cpp" / "hik_tm56_live.cpp"
    if BACKEND.exists() and BACKEND.stat().st_mtime >= source.stat().st_mtime:
        return
    print("正在构建实时预览后端……", file=sys.stderr)
    subprocess.run(
        ["make", "-C", str(ROOT), "bin/hik_tm56_live"],
        check=True,
    )


def read_exact(stream, size: int) -> bytes | None:
    chunks: list[bytes] = []
    remaining = size
    while remaining:
        chunk = stream.read(remaining)
        if not chunk:
            return None
        chunks.append(chunk)
        remaining -= len(chunk)
    return b"".join(chunks)


def read_frame_header(stream) -> bytes | None:
    """Find the next wire header, tolerating unexpected bytes from vendor code."""
    prefix = read_exact(stream, 4)
    if prefix is None:
        return None
    while prefix != b"TM56":
        byte = read_exact(stream, 1)
        if byte is None:
            return None
        prefix = prefix[1:] + byte
    remainder = read_exact(stream, HEADER.size - 4)
    return None if remainder is None else prefix + remainder


class Preview:
    def __init__(self, args: argparse.Namespace) -> None:
        try:
            import tkinter as tk
            from tkinter import ttk
        except ImportError as error:
            raise SystemExit("缺少 Tk：请安装 python3-tk 后重试") from error

        self.tk = tk
        try:
            self.root = tk.Tk()
        except tk.TclError as error:
            raise SystemExit(f"无法打开图形窗口，请检查 DISPLAY/桌面会话：{error}") from error
        self.root.title("TM56 实时预览")
        self.root.resizable(False, False)

        self.canvas = tk.Canvas(self.root, width=640, height=512, background="black", highlightthickness=0)
        self.canvas.pack()
        self.canvas.create_text(320, 256, text="正在连接相机并等待首帧……", fill="white")
        self.status = tk.StringVar(value="正在启动 HCUSBSDK……")
        ttk.Label(self.root, textvariable=self.status, padding=(8, 5)).pack(fill=tk.X)
        ttk.Label(
            self.root,
            text="画面中心十字处为中心温度；Esc / Q / 关闭窗口退出（本程序不录像）",
            padding=(8, 0, 8, 7),
        ).pack(fill=tk.X)
        self.root.protocol("WM_DELETE_WINDOW", self.close)
        self.root.bind("<Escape>", lambda _event: self.close())
        self.root.bind("q", lambda _event: self.close())
        self.root.bind("Q", lambda _event: self.close())

        command = [str(BACKEND), "--fps", str(args.fps)]
        if args.serial:
            command += ["--serial", args.serial]
        if args.sdk_lib_dir:
            command += ["--sdk-lib-dir", args.sdk_lib_dir]
        read_fd, write_fd = os.pipe()
        command += ["--output-fd", str(write_fd)]
        try:
            self.process = subprocess.Popen(
                command,
                stdout=subprocess.DEVNULL,
                stderr=subprocess.PIPE,
                bufsize=0,
                pass_fds=(write_fd,),
            )
        except OSError:
            os.close(read_fd)
            os.close(write_fd)
            self.root.destroy()
            raise
        os.close(write_fd)
        self.frame_stream = os.fdopen(read_fd, "rb", buffering=0)
        self.frames: queue.Queue[tuple[int, int, int, int, int, int, bytes]] = queue.Queue(maxsize=2)
        self.errors: queue.Queue[str] = queue.Queue()
        self.closed = False
        self.failed = False
        threading.Thread(target=self._read_frames, daemon=True).start()
        threading.Thread(target=self._read_errors, daemon=True).start()
        self.root.after(15, self._poll)

    def _read_frames(self) -> None:
        while True:
            data = read_frame_header(self.frame_stream)
            if data is None:
                return
            magic, version, header_size, width, height, number, low, high, center, _pad, size = HEADER.unpack(data)
            if magic != b"TM56" or version != 1 or header_size != HEADER.size:
                self.errors.put(
                    f"预览协议版本不匹配：magic={magic!r}, version={version}, header={header_size}"
                )
                return
            expected_size = width * height * 3
            if width != 640 or height != 512 or size != expected_size:
                self.errors.put(
                    f"预览帧尺寸异常：{width}×{height}, RGB 字节={size}, 预期={expected_size}"
                )
                return
            rgb = read_exact(self.frame_stream, size)
            if rgb is None:
                return
            item = (width, height, number, low, high, center, rgb)
            try:
                self.frames.put_nowait(item)
            except queue.Full:
                try:
                    self.frames.get_nowait()
                except queue.Empty:
                    pass
                self.frames.put_nowait(item)

    def _read_errors(self) -> None:
        assert self.process.stderr is not None
        for raw in iter(self.process.stderr.readline, b""):
            line = raw.decode("utf-8", "replace").strip()
            if line:
                print(line, file=sys.stderr)
                if line.startswith("ERROR:"):
                    self.errors.put(line[6:].strip())

    def _poll(self) -> None:
        if self.closed or self.failed:
            return
        latest = None
        while True:
            try:
                latest = self.frames.get_nowait()
            except queue.Empty:
                break
        if latest is not None:
            width, height, number, low, high, center, rgb = latest
            ppm = f"P6\n{width} {height}\n255\n".encode("ascii") + rgb
            image = self.tk.PhotoImage(data=ppm, format="PPM")
            # Crosshair is deliberately drawn in the UI, leaving vendor pixels untouched.
            canvas = self.canvas
            canvas.delete("all")
            canvas.create_image(0, 0, image=image, anchor=self.tk.NW)
            canvas.image = image
            cx, cy = width // 2, height // 2
            canvas.create_line(cx - 10, cy, cx + 10, cy, fill="white")
            canvas.create_line(cx, cy - 10, cx, cy + 10, fill="white")
            self.status.set(
                f"实时画面  {width}×{height}  帧号 {number}    "
                f"最低 {low / 10:.1f}℃   中心 {center / 10:.1f}℃   最高 {high / 10:.1f}℃"
            )
        try:
            error = self.errors.get_nowait()
        except queue.Empty:
            error = None
        if error:
            self._show_failure(error)
            return
        if self.process.poll() is not None and latest is None:
            self._show_failure("取流进程已退出，请查看终端中的错误信息")
            return
        self.root.after(15, self._poll)

    def _show_failure(self, error: str) -> None:
        """Keep Tk alive and show the failure without entering a nested dialog loop."""
        self.failed = True
        self.status.set(f"预览失败：{error}")
        self.canvas.delete("all")
        self.canvas.create_text(
            320,
            245,
            text="TM56 预览失败",
            fill="#ff6b6b",
            font=("TkDefaultFont", 18, "bold"),
        )
        self.canvas.create_text(
            320,
            285,
            text=error,
            fill="white",
            width=580,
            justify=self.tk.CENTER,
        )
        if self.process.poll() is None:
            self.process.terminate()

    def close(self) -> None:
        if self.closed:
            return
        self.closed = True
        if self.process.poll() is None:
            self.process.terminate()
            try:
                self.process.wait(timeout=3)
            except subprocess.TimeoutExpired:
                self.process.kill()
                self.process.wait()
        self.frame_stream.close()
        self.root.destroy()

    def run(self) -> None:
        try:
            self.root.mainloop()
        finally:
            self.close()


def main() -> int:
    args = parse_args()
    if not 1 <= args.fps <= 30:
        raise SystemExit("--fps 必须在 1 到 30 之间")
    ensure_backend()
    Preview(args).run()
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
