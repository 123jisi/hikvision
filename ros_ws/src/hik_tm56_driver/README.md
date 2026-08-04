# Hikvision TM56 ROS 1 driver

Long-running ROS Noetic driver for the Hikvision TM56 radiometric thermal camera.
The package keeps the HCUSBSDK and TM56 frame layout behind a ROS-independent C++
library. Robot algorithms consume a stable ROS contract and do not call vendor APIs.

完整的目标机迁移、udev、安装、systemd、验收和回滚步骤见
[中文迁移部署指南](docs/DEPLOYMENT_ZH.md)。

## Runtime data contract

With the default node name `thermal_camera`, the driver publishes:

| Topic | Type | Contract |
| --- | --- | --- |
| `/thermal_camera/temperature/image_raw` | `sensor_msgs/Image` | `32FC1`, degrees Celsius, selected output profile (default 640x512) |
| `/thermal_camera/image_raw` | `sensor_msgs/Image` | `bgr8` rendering supplied by the camera, selected output profile |
| `/thermal_camera/camera_info` | `sensor_msgs/CameraInfo` | Calibration and the same header as both images |
| `/diagnostics` | `diagnostic_msgs/DiagnosticArray` | Connection, rate, drops, invalid frames and settings |

All messages derived from one composite SDK frame use the same `header.stamp`,
`header.seq`, and `frame_id`. The default frame is
`thermal_camera_optical_frame`. The robot's URDF owns the transform between this
optical frame and the robot body. `header.seq` is a driver-owned monotonic frame
counter shared by all outputs; the publishers preserve it instead of letting
roscpp replace it with independent per-topic counters. HCUSBSDK's `nFrameNum` is
used only for diagnostics because it is not a reliable per-frame counter on the
validated Linux stream-8 path.

`temperature_raw/image_raw` can optionally publish the TM56-native little-endian
`16UC1` values at the native 640x512 resolution. Its conversion is
`C = raw / 64 - 50`. This topic is a vendor
debug interface, not part of the cross-camera algorithm contract.

## Services

| Service | Type | Purpose |
| --- | --- | --- |
| `~get_thermometry` | `hik_tm56_driver/GetThermometry` | Reliable settings readback |
| `~set_thermometry` | `hik_tm56_driver/SetThermometry` | Explicit persistent device update plus readback |
| `~trigger_nuc` | `std_srvs/Trigger` | One manual non-uniformity correction |

The node never writes thermometry settings at startup. `set_thermometry` waits on
`USB_GetCommandState` and performs a readback. Range ID 2 is the TM56 low range
(-20..150 C); range ID 3 is the high range (100..550 C). Distance correction is
limited by the device API to 0.3..2.0 m.

Firmware updates, factory reset, reboot, and calibration-file writes are
intentionally excluded from the resident robot driver.

## SDK layout and architecture selection

One source tree supports both native targets. It does not create a universal
binary: build the driver separately on each machine.

```text
hikvision/
├── sdk/
│   ├── x86_64/{include,lib,doc,demo}/
│   └── aarch64/{include,lib,doc,demo}/
└── ros_ws/src/hik_tm56_driver/
```

CMake maps `CMAKE_SYSTEM_PROCESSOR` to `x86_64` or `aarch64` and selects the
matching bundled SDK automatically. Configuration fails early if the selected
SDK architecture differs from the target or if its ELF machine type is wrong.

The active aarch64 SDK is HCUSBSDK 2.6.2.15. All of its shared libraries have a
GLIBC 2.17 baseline, so they are compatible with the Orin Ubuntu 20.04 userland
(glibc 2.31). The older incompatible ARM package is retained only under
`sdk/archive/`; CMake scans the active libraries and rejects future ABI
mismatches during configuration.

Build natively on either x86_64 or NVIDIA Orin:

```bash
cd ros_ws
source /opt/ros/noetic/setup.bash
catkin_make \
  -DPYTHON_EXECUTABLE=/usr/bin/python3 \
  -DCMAKE_BUILD_TYPE=RelWithDebInfo
source devel/setup.bash
```

`HCUSBSDK_ARCH` normally stays `auto`. It can be specified for auditing, but it
must match the target:

```bash
catkin_make -DHCUSBSDK_ARCH=aarch64
```

For a separately installed SDK using the normalized `include/` and `lib/`
layout, set its root:

```bash
catkin_make -DHCUSBSDK_ROOT=/opt/hikvision/hcusb-sdk/aarch64
```

For an untouched vendor archive or another layout, override both directories:

```bash
catkin_make \
  -DHCUSBSDK_INCLUDE_DIR=/opt/hikvision/include \
  -DHCUSBSDK_LIBRARY_DIR=/opt/hikvision/library/armLinux
```

The x86_64 distribution contains seven libraries configured through
`USB_SetSDKLocalCfg`; the smaller aarch64 distribution contains only `libusb`
and `libuvc`, so only those available ARM load paths are configured. This still
happens before `USB_Init`.

`catkin_make install` copies the selected architecture's `.so` files beside the
installed node and gives the node a relative rpath. An installed workspace can
therefore be moved as a unit without retaining the build-time SDK absolute path.

## Run

```bash
source /opt/ros/noetic/setup.bash
source ros_ws/devel/setup.bash
roslaunch hik_tm56_driver hik_tm56.launch serial:=F10615613
```

### Output resolution profiles

The TM56 detector and radiometric SDK stream have one native resolution:
640x512. A launch-time `resolution` argument can reduce the stable ROS outputs
for consumers that need less bandwidth or processing load:

| `resolution` | Reduction | Approximate stable-topic payload at 30 fps |
| --- | --- | --- |
| `640x512` | Native (default) | 68.8 MB/s (`32FC1` + `bgr8`) |
| `320x256` | 2x per axis | 17.2 MB/s |
| `160x128` | 4x per axis | 4.3 MB/s |

```bash
roslaunch hik_tm56_driver hik_tm56.launch \
  serial:=F10615613 resolution:=320x256
```

Temperature pixels are block-averaged, the BGR image is area-averaged, and
`CameraInfo` dimensions/intrinsics are scaled to match. Acquisition remains
640x512, so selecting a smaller profile does not change the sensor's optical
detail or reduce USB input bandwidth. The optional vendor-native
`temperature_raw/image_raw` debug topic intentionally remains 640x512. Any
other `resolution` value is rejected at startup with the supported profile list.

Inspect the contract:

```bash
rostopic hz /thermal_camera/temperature/image_raw
rostopic echo -n 1 /thermal_camera/camera_info
rosservice call /thermal_camera/get_thermometry
rosrun rqt_image_view rqt_image_view /thermal_camera/image_raw
```

## ROS live preview

Start the driver and the dedicated ROS preview window together:

```bash
roslaunch hik_tm56_driver tm56_preview.launch serial:=F10615613
```

The window subscribes to the stable ROS topics and displays the `bgr8` image
with synchronized full-frame minimum, center, and maximum temperatures from the
`32FC1` image. The preview process does not load HCUSBSDK and does not record.

If the driver (or a rosbag/remote publisher) is already running, start only the
viewer with either command:

```bash
rosrun hik_tm56_driver tm56_ros_preview.py
roslaunch hik_tm56_driver tm56_preview.launch start_driver:=false
```

For remapped camera namespaces:

```bash
rosrun hik_tm56_driver tm56_ros_preview.py _camera_namespace:=/my_camera
```

Close the window or press `Esc` / `Q` to stop the preview. When using the
combined launch file, closing the required preview node also shuts down the
driver started by that launch.

Verify encodings, dimensions, payload sizes, plausible temperatures, and the
shared header across a temperature/image/CameraInfo triplet:

```bash
rosrun hik_tm56_driver verify_topics.py
```

Use a calibration file with:

```bash
roslaunch hik_tm56_driver hik_tm56.launch \
  camera_info_url:=file:///absolute/path/tm56_calibration.yaml
```

## Reliability model

The SDK callback only timestamps, copies and enqueues a frame. A worker validates
and parses it, converts images and publishes ROS messages. The bounded queue drops
the oldest frame under overload to keep robot perception current. Every drop is
reported in diagnostics.

If no valid frame arrives within `frame_timeout`, the node closes the channel,
logs out and retries at `reconnect_interval`. Shutdown order is channel stop,
device logout, then SDK cleanup.

## Data volume

At the native 640x512 profile and 30 fps, `32FC1` temperature data is about
39 MB/s and `bgr8` visual data about 29.5 MB/s before ROS overhead. Smaller
output profiles reduce ROS transport and recording volume by 4x or 16x, but do
not reduce USB input bandwidth. Record only the topics required for a test. Use
rosbag when synchronization with robot sensors matters; retain
the existing TSEQ tooling for compact thermal-only datasets.

## USB permissions

A persistent udev rule is preferred to changing a transient USB bus path:

```udev
SUBSYSTEM=="usb", ATTR{idVendor}=="2bdf", ATTR{idProduct}=="0102", MODE="0660", GROUP="plugdev", TAG+="uaccess"
```

Reload the rules and reconnect the camera after installing it.
