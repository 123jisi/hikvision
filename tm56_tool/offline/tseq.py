"""Reader/writer helpers for the Thermal Test Sequence v1 format.

This module intentionally uses only the Python standard library so captured
sessions remain usable on a clean test computer.
"""

from __future__ import annotations

import array
import dataclasses
import os
import struct
import sys
import zlib
from pathlib import Path
from typing import Iterator, Optional


FILE_HEADER = struct.Struct("<8sIIIIiiQ88s")
FRAME_HEADER = struct.Struct("<IIIIQQQqqII")
FILE_MAGIC = b"TSEQV1\0\0"
FRAME_MAGIC = 0x4D415246
INVALID_TEMPERATURE = -32768


@dataclasses.dataclass(frozen=True)
class SequenceInfo:
    version: int
    width: int
    height: int
    unit_millicelsius: int
    invalid_value: int
    created_unix_ns: int
    frame_count: int


@dataclasses.dataclass(frozen=True)
class FrameMeta:
    flags: int
    payload_bytes: int
    sequence: int
    host_monotonic_ns: int
    host_unix_ns: int
    source_frame_number: int
    source_stamp: int
    payload_crc32: int


@dataclasses.dataclass
class Frame:
    meta: FrameMeta
    values: array.array
    unit_celsius: float
    invalid_value: int

    def celsius_at(self, x: int, y: int, width: int) -> Optional[float]:
        value = self.values[y * width + x]
        if value == self.invalid_value:
            return None
        return value * self.unit_celsius


class Reader:
    def __init__(self, path: os.PathLike[str] | str, verify_crc: bool = True):
        self.path = Path(path)
        self.verify_crc = verify_crc
        self._file = self.path.open("rb")
        raw = self._file.read(FILE_HEADER.size)
        if len(raw) != FILE_HEADER.size:
            raise ValueError(f"{self.path}: truncated TSEQ header")
        magic, header_size, version, width, height, unit_mc, invalid, created_ns, _ = FILE_HEADER.unpack(raw)
        if magic != FILE_MAGIC:
            raise ValueError(f"{self.path}: invalid TSEQ magic")
        if header_size != FILE_HEADER.size:
            raise ValueError(f"{self.path}: unsupported file header size {header_size}")
        if version != 1:
            raise ValueError(f"{self.path}: unsupported TSEQ version {version}")
        self.payload_bytes = width * height * 2
        self.record_bytes = FRAME_HEADER.size + self.payload_bytes
        file_size = self.path.stat().st_size
        data_size = file_size - header_size
        if data_size < 0 or data_size % self.record_bytes:
            raise ValueError(f"{self.path}: incomplete frame record at end of file")
        self.info = SequenceInfo(
            version=version,
            width=width,
            height=height,
            unit_millicelsius=unit_mc,
            invalid_value=invalid,
            created_unix_ns=created_ns,
            frame_count=data_size // self.record_bytes,
        )

    def close(self) -> None:
        self._file.close()

    def __enter__(self) -> "Reader":
        return self

    def __exit__(self, *_args) -> None:
        self.close()

    def read_frame(self, index: int) -> Frame:
        if index < 0:
            index += self.info.frame_count
        if not 0 <= index < self.info.frame_count:
            raise IndexError(index)
        offset = FILE_HEADER.size + index * self.record_bytes
        self._file.seek(offset)
        raw_header = self._file.read(FRAME_HEADER.size)
        fields = FRAME_HEADER.unpack(raw_header)
        magic, header_size, flags, payload_bytes, seq, mono, unix, source_num, stamp, crc, _ = fields
        if magic != FRAME_MAGIC or header_size != FRAME_HEADER.size:
            raise ValueError(f"{self.path}: corrupt frame header at index {index}")
        if payload_bytes != self.payload_bytes:
            raise ValueError(f"{self.path}: frame {index} has unexpected payload size")
        payload = self._file.read(payload_bytes)
        if len(payload) != payload_bytes:
            raise ValueError(f"{self.path}: truncated frame {index}")
        if self.verify_crc and (zlib.crc32(payload) & 0xFFFFFFFF) != crc:
            raise ValueError(f"{self.path}: CRC mismatch in frame {index}")
        values = array.array("h")
        values.frombytes(payload)
        if sys.byteorder != "little":
            values.byteswap()
        meta = FrameMeta(flags, payload_bytes, seq, mono, unix, source_num, stamp, crc)
        return Frame(meta, values, self.info.unit_millicelsius / 1000.0, self.info.invalid_value)

    def frames(self, start: int = 0, stop: Optional[int] = None, step: int = 1) -> Iterator[Frame]:
        if stop is None:
            stop = self.info.frame_count
        for index in range(start, stop, step):
            yield self.read_frame(index)


def locate_tseq(session_or_file: os.PathLike[str] | str) -> Path:
    path = Path(session_or_file)
    if path.is_file():
        return path
    candidate = path / "capture" / "temperature.tseq"
    if candidate.is_file():
        return candidate
    raise FileNotFoundError(f"temperature.tseq not found under {path}")


def roi_bounds(text: str, width: int, height: int) -> tuple[int, int, int, int]:
    try:
        x, y, w, h = (int(part.strip()) for part in text.split(","))
    except Exception as exc:
        raise ValueError("ROI must be x,y,width,height") from exc
    if w <= 0 or h <= 0 or x < 0 or y < 0 or x + w > width or y + h > height:
        raise ValueError(f"ROI {text} exceeds {width}x{height}")
    return x, y, w, h


def valid_roi_values(frame: Frame, width: int, roi: tuple[int, int, int, int]):
    x, y, w, h = roi
    scale = frame.unit_celsius
    invalid = frame.invalid_value
    for row in range(y, y + h):
        base = row * width + x
        for index in range(base, base + w):
            value = frame.values[index]
            if value != invalid:
                yield value * scale
