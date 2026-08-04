#!/usr/bin/python3
"""Tk live viewer for the stable TM56 ROS image contract.

This process never loads HCUSBSDK.  It consumes synchronized bgr8 and 32FC1
sensor_msgs/Image messages, so it also works with remote publishers and rosbag.
"""

import array
import math
import sys
import threading
import time

import rospy
from sensor_msgs.msg import Image


SUPPORTED_DIMENSIONS = {(640, 512), (320, 256), (160, 128)}
DEFAULT_NAMESPACE = "/thermal_camera"


def header_key(message):
    return (
        message.header.seq,
        message.header.stamp.secs,
        message.header.stamp.nsecs,
        message.header.frame_id,
    )


def validate_visual(message):
    if message.encoding != "bgr8":
        raise ValueError("画面编码为 %r，预期 bgr8" % message.encoding)
    if (message.width, message.height) not in SUPPORTED_DIMENSIONS:
        raise ValueError("画面尺寸为 %dx%d，不是支持的输出档位" %
                         (message.width, message.height))
    if message.step != message.width * 3:
        raise ValueError("画面 step=%d，预期 %d" % (message.step, message.width * 3))
    if len(message.data) != message.step * message.height:
        raise ValueError("画面数据长度为 %d，预期 %d" %
                         (len(message.data), message.step * message.height))


def validate_temperature(message):
    if message.encoding != "32FC1":
        raise ValueError("温度编码为 %r，预期 32FC1" % message.encoding)
    if (message.width, message.height) not in SUPPORTED_DIMENSIONS:
        raise ValueError("温度尺寸为 %dx%d，不是支持的输出档位" %
                         (message.width, message.height))
    if message.step != message.width * 4:
        raise ValueError("温度 step=%d，预期 %d" % (message.step, message.width * 4))
    if len(message.data) != message.step * message.height:
        raise ValueError("温度数据长度为 %d，预期 %d" %
                         (len(message.data), message.step * message.height))


def bgr_to_ppm(message):
    """Convert tightly packed ROS bgr8 bytes to a Tk-compatible PPM image."""
    source = message.data
    rgb = bytearray(len(source))
    rgb[0::3] = source[2::3]
    rgb[1::3] = source[1::3]
    rgb[2::3] = source[0::3]
    header = "P6\n%d %d\n255\n" % (message.width, message.height)
    return header.encode("ascii") + rgb


def temperature_summary(message):
    values = array.array("f")
    values.frombytes(message.data)
    message_big_endian = bool(message.is_bigendian)
    host_big_endian = sys.byteorder == "big"
    if message_big_endian != host_big_endian:
        values.byteswap()
    if not values:
        raise ValueError("温度矩阵为空")

    # The driver contract produces finite values. Built-in min/max avoids a
    # Python-level 640x512 loop and keeps the Tk window responsive at 15 fps.
    minimum = min(values)
    maximum = max(values)
    center_index = (message.height // 2) * message.width + message.width // 2
    center = values[center_index]
    if not math.isfinite(minimum) or not math.isfinite(maximum) or not math.isfinite(center):
        raise ValueError("温度矩阵包含无效值，无法计算最低/中心/最高温")
    return minimum, center, maximum


class SynchronizedInbox:
    """Small exact-header synchronizer that always favors the newest frame."""

    def __init__(self):
        self._lock = threading.Lock()
        self._visual = {}
        self._temperature = {}
        self._latest = None
        self._error = None
        self._received = 0
        self._last_received = 0.0

    def visual_callback(self, message):
        try:
            validate_visual(message)
            self._insert(message, True)
        except Exception as error:
            self._set_error(str(error))

    def temperature_callback(self, message):
        try:
            validate_temperature(message)
            self._insert(message, False)
        except Exception as error:
            self._set_error(str(error))

    def _set_error(self, message):
        with self._lock:
            self._error = message

    def _insert(self, message, visual):
        key = header_key(message)
        with self._lock:
            own = self._visual if visual else self._temperature
            other = self._temperature if visual else self._visual
            own[key] = message
            partner = other.pop(key, None)
            if partner is not None:
                own.pop(key, None)
                if visual:
                    if (message.width, message.height) != (partner.width, partner.height):
                        self._error = "画面与温度矩阵尺寸不一致"
                        return
                    self._latest = (message, partner)
                else:
                    if (partner.width, partner.height) != (message.width, message.height):
                        self._error = "画面与温度矩阵尺寸不一致"
                        return
                    self._latest = (partner, message)
                self._received += 1
                self._last_received = time.monotonic()
            # Retain a few unmatched messages because the two ROS callback
            # threads can arrive in either order. Never let large images pile up.
            for pending in (self._visual, self._temperature):
                while len(pending) > 4:
                    pending.pop(next(iter(pending)))

    def take(self):
        with self._lock:
            latest = self._latest
            self._latest = None
            error = self._error
            self._error = None
            return latest, error, self._received, self._last_received


class RosPreview:
    def __init__(self):
        try:
            import tkinter as tk
        except ImportError as error:
            raise RuntimeError("缺少 Tkinter，请安装 python3-tk") from error

        self._tk = tk
        self._closed = False
        self._rendered = 0
        self._inbox = SynchronizedInbox()
        camera_namespace = rospy.get_param("~camera_namespace", DEFAULT_NAMESPACE).rstrip("/")
        self._image_topic = rospy.get_param("~image_topic", camera_namespace + "/image_raw")
        self._temperature_topic = rospy.get_param(
            "~temperature_topic", camera_namespace + "/temperature/image_raw"
        )
        self._display_fps = min(30.0, max(1.0, float(rospy.get_param("~display_fps", 15.0))))
        self._frame_timeout = max(0.5, float(rospy.get_param("~frame_timeout", 2.0)))
        self._period_ms = max(1, int(round(1000.0 / self._display_fps)))

        try:
            self._root = tk.Tk()
        except tk.TclError as error:
            raise RuntimeError("无法打开图形窗口，请检查 DISPLAY/桌面会话：%s" % error) from error
        self._root.title(rospy.get_param("~window_title", "TM56 ROS 实时预览"))
        self._root.resizable(False, False)
        self._canvas = tk.Canvas(
            self._root, width=640, height=512,
            background="black", highlightthickness=0
        )
        self._canvas.pack()
        self._canvas.create_text(320, 256, text="正在等待 ROS 图像与温度 Topic……", fill="white")
        self._status = tk.StringVar(value=self._waiting_text())
        tk.Label(self._root, textvariable=self._status, anchor="w", padx=8, pady=5).pack(fill=tk.X)
        tk.Label(
            self._root,
            text="中心十字处为中心温度；Esc / Q / 关闭窗口退出（预览节点不访问 SDK、不录像）",
            anchor="w", padx=8, pady=3,
        ).pack(fill=tk.X)
        self._root.protocol("WM_DELETE_WINDOW", self.close)
        self._root.bind("<Escape>", lambda _event: self.close())
        self._root.bind("q", lambda _event: self.close())
        self._root.bind("Q", lambda _event: self.close())

        buffer_size = 4 * 1024 * 1024
        self._visual_subscriber = rospy.Subscriber(
            self._image_topic, Image, self._inbox.visual_callback,
            queue_size=1, buff_size=buffer_size, tcp_nodelay=True
        )
        self._temperature_subscriber = rospy.Subscriber(
            self._temperature_topic, Image, self._inbox.temperature_callback,
            queue_size=1, buff_size=buffer_size, tcp_nodelay=True
        )
        rospy.loginfo("TM56 ROS preview waiting for %s and %s",
                      self._image_topic, self._temperature_topic)
        self._root.after(self._period_ms, self._poll)

    def _waiting_text(self):
        return "等待同步帧：%s  +  %s" % (self._image_topic, self._temperature_topic)

    def _poll(self):
        if self._closed:
            return
        if rospy.is_shutdown():
            self.close(signal_ros=False)
            return
        latest, error, received, last_received = self._inbox.take()
        if error:
            self._show_error(error)
        elif latest is not None:
            try:
                self._render(latest[0], latest[1], received)
            except Exception as render_error:
                self._show_error(str(render_error))
        elif last_received and time.monotonic() - last_received > self._frame_timeout:
            self._status.set(
                "ROS 数据超时 %.1fs；等待 Driver 恢复……" % (time.monotonic() - last_received)
            )
        elif not last_received:
            self._status.set(self._waiting_text())
        self._root.after(self._period_ms, self._poll)

    def _render(self, visual, temperature, received):
        ppm = bgr_to_ppm(visual)
        photo = self._tk.PhotoImage(data=ppm, format="PPM")
        minimum, center, maximum = temperature_summary(temperature)
        self._canvas.configure(width=visual.width, height=visual.height)
        self._canvas.delete("all")
        self._canvas.create_image(0, 0, image=photo, anchor=self._tk.NW)
        self._canvas.image = photo
        cx, cy = visual.width // 2, visual.height // 2
        self._canvas.create_line(cx - 10, cy, cx + 10, cy, fill="white")
        self._canvas.create_line(cx, cy - 10, cx, cy + 10, fill="white")
        self._status.set(
            "ROS 同步帧 %d  seq=%d  %dx%d    最低 %.1f℃   中心 %.1f℃   最高 %.1f℃" %
            (received, visual.header.seq, visual.width, visual.height,
             minimum, center, maximum)
        )
        self._rendered += 1
        if self._rendered == 1:
            rospy.loginfo(
                "TM56 ROS preview received first synchronized frame: seq=%d, %dx%d",
                visual.header.seq, visual.width, visual.height,
            )

    def _show_error(self, message):
        rospy.logerr_throttle(2.0, "TM56 preview: %s", message)
        self._status.set("预览数据错误：" + message)

    def close(self, signal_ros=True):
        if self._closed:
            return
        self._closed = True
        self._visual_subscriber.unregister()
        self._temperature_subscriber.unregister()
        if signal_ros and not rospy.is_shutdown():
            rospy.signal_shutdown("preview window closed")
        try:
            self._root.destroy()
        except self._tk.TclError:
            pass

    def run(self):
        try:
            self._root.mainloop()
        finally:
            self.close()


def main():
    rospy.init_node("tm56_ros_preview")
    try:
        RosPreview().run()
    except Exception as error:
        rospy.logfatal("TM56 ROS preview failed: %s", error)
        return 1
    return 0


if __name__ == "__main__":
    sys.exit(main())
