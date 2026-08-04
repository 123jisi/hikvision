#!/usr/bin/python3
"""Verify the live TM56 ROS topic contract without changing camera settings."""

import math
import struct
import sys
import threading

import rospy
from sensor_msgs.msg import CameraInfo, Image

SUPPORTED_RESOLUTIONS = {
    "640x512": (640, 512),
    "native": (640, 512),
    "320x256": (320, 256),
    "half": (320, 256),
    "160x128": (160, 128),
    "quarter": (160, 128),
}


def header_key(message):
    stamp = message.header.stamp
    return message.header.seq, stamp.secs, stamp.nsecs, message.header.frame_id


class ContractVerifier:
    def __init__(self, camera_namespace, expected_dimensions):
        self._namespace = camera_namespace.rstrip("/")
        self._expected_dimensions = expected_dimensions
        self._lock = threading.Lock()
        self._complete = threading.Event()
        self._errors = []
        self._temperature = {}
        self._visual = {}
        self._camera_info = {}
        self._sample_range = None

        self._subscribers = [
            rospy.Subscriber(
                self._namespace + "/temperature/image_raw",
                Image,
                self._on_temperature,
                queue_size=2,
            ),
            rospy.Subscriber(
                self._namespace + "/image_raw", Image, self._on_visual, queue_size=2
            ),
            rospy.Subscriber(
                self._namespace + "/camera_info",
                CameraInfo,
                self._on_camera_info,
                queue_size=2,
            ),
        ]

    def _record_error(self, message):
        with self._lock:
            self._errors.append(message)
            self._complete.set()

    def _on_temperature(self, message):
        try:
            if message.encoding != "32FC1":
                raise ValueError("temperature encoding is %r, expected '32FC1'" % message.encoding)
            if (message.width, message.height) != self._expected_dimensions:
                raise ValueError(
                    "temperature dimensions are %dx%d, expected %dx%d"
                    % ((message.width, message.height) + self._expected_dimensions)
                )
            if message.step != message.width * 4:
                raise ValueError("temperature step is %d" % message.step)
            if len(message.data) != message.step * message.height:
                raise ValueError("temperature payload length is %d" % len(message.data))

            byte_order = ">" if message.is_bigendian else "<"
            pixels = message.width * message.height
            stride = max(1, pixels // 1024)
            samples = [
                struct.unpack_from(byte_order + "f", message.data, index * 4)[0]
                for index in range(0, pixels, stride)
            ]
            finite = [value for value in samples if math.isfinite(value)]
            if not finite:
                raise ValueError("temperature image has no finite sampled pixels")
            if min(finite) < -100.0 or max(finite) > 1000.0:
                raise ValueError(
                    "sampled temperature range is implausible: %.3f..%.3f C"
                    % (min(finite), max(finite))
                )
            with self._lock:
                self._temperature[header_key(message)] = True
                self._sample_range = (min(finite), max(finite))
                self._check_complete_locked()
        except Exception as error:  # ROS callbacks must report, not silently die.
            self._record_error(str(error))

    def _on_visual(self, message):
        try:
            if message.encoding != "bgr8":
                raise ValueError("visual encoding is %r, expected 'bgr8'" % message.encoding)
            if (message.width, message.height) != self._expected_dimensions:
                raise ValueError(
                    "visual dimensions are %dx%d, expected %dx%d"
                    % ((message.width, message.height) + self._expected_dimensions)
                )
            if message.step != message.width * 3:
                raise ValueError("visual step is %d" % message.step)
            if len(message.data) != message.step * message.height:
                raise ValueError("visual payload length is %d" % len(message.data))
            with self._lock:
                self._visual[header_key(message)] = True
                self._check_complete_locked()
        except Exception as error:
            self._record_error(str(error))

    def _on_camera_info(self, message):
        try:
            if (message.width, message.height) != self._expected_dimensions:
                raise ValueError(
                    "CameraInfo dimensions are %dx%d, expected %dx%d"
                    % ((message.width, message.height) + self._expected_dimensions)
                )
            with self._lock:
                self._camera_info[header_key(message)] = True
                self._check_complete_locked()
        except Exception as error:
            self._record_error(str(error))

    def _check_complete_locked(self):
        common = set(self._temperature) & set(self._visual) & set(self._camera_info)
        if len(common) >= 3:
            self._complete.set()
        for collection in (self._temperature, self._visual, self._camera_info):
            while len(collection) > 20:
                collection.pop(next(iter(collection)))

    def wait(self, timeout):
        if not self._complete.wait(timeout):
            with self._lock:
                common = set(self._temperature) & set(self._visual) & set(self._camera_info)
                raise RuntimeError(
                    "timed out waiting for a synchronized temperature/image/CameraInfo "
                    "frame (temperature=%d, visual=%d, camera_info=%d, common=%d)"
                    % (
                        len(self._temperature),
                        len(self._visual),
                        len(self._camera_info),
                        len(common),
                    )
                )
        with self._lock:
            if self._errors:
                raise RuntimeError("; ".join(self._errors))
            common = set(self._temperature) & set(self._visual) & set(self._camera_info)
            if len(common) < 3:
                raise RuntimeError("messages arrived, but their ROS headers did not match")
            ordered = sorted(common, key=lambda key: (key[1], key[2]))
            for previous, current in zip(ordered, ordered[1:]):
                if current[0] != (previous[0] + 1) % (2**32):
                    raise RuntimeError(
                        "ROS frame sequence is not consecutive: %d -> %d"
                        % (previous[0], current[0])
                    )
                if current[3] != previous[3]:
                    raise RuntimeError("frame_id changed inside the verified sequence")
            return ordered[-1], self._sample_range, len(ordered)


def main():
    rospy.init_node("verify_tm56_topics", anonymous=True)
    camera_namespace = rospy.get_param("~camera", "/thermal_camera")
    timeout = float(rospy.get_param("~timeout", 10.0))
    resolution = rospy.get_param(
        "~resolution",
        rospy.get_param(camera_namespace.rstrip("/") + "/resolution", "640x512"),
    )
    if resolution not in SUPPORTED_RESOLUTIONS:
        rospy.logerr("unsupported expected resolution %r", resolution)
        return 1
    verifier = ContractVerifier(camera_namespace, SUPPORTED_RESOLUTIONS[resolution])
    try:
        key, sample_range, frame_count = verifier.wait(timeout)
    except Exception as error:
        rospy.logerr("TM56 topic contract verification failed: %s", error)
        return 1
    rospy.loginfo(
        "TM56 topic contract verified across %d synchronized frames: "
        "seq=%d stamp=%d.%09d frame_id=%s, "
        "resolution=%s sampled_temperature=%.3f..%.3f C",
        frame_count,
        key[0],
        key[1],
        key[2],
        key[3],
        resolution,
        sample_range[0],
        sample_range[1],
    )
    return 0


if __name__ == "__main__":
    sys.exit(main())
