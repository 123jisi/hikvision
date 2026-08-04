# 海康 TM56 ROS 驱动迁移与机器人部署指南

本文用于把 `hik_tm56_driver` 从当前开发机迁移到机器人计算机，并完成依赖安装、
USB 权限、构建、启动、验收、开机自启和故障排查。

本文对应的平台状态：

| 项目 | 基线 |
| --- | --- |
| 操作系统 | Ubuntu 20.04 x86_64（已验收）；NVIDIA Orin Ubuntu 20.04（SDK ABI 已兼容，待真机验收） |
| ROS | ROS 1 Noetic |
| HCUSBSDK | x86_64：2.6.0.3；aarch64：2.6.2.15（GLIBC 2.17 基线） |
| 相机 | Hikvision TM56，USB VID:PID `2bdf:0102` |
| 已验证序列号 | `F10615613` |
| 输出尺寸/帧率 | 640×512，约 30 Hz |
| 温度主 Topic | `sensor_msgs/Image`，`32FC1`，单位 °C |

两种平台共用 Driver 源码和 ROS 接口，但不能共用构建产物或厂家 `.so`。Orin 必须使用
`sdk/aarch64` 在 Orin 上重新构建；x86_64 必须使用 `sdk/x86_64`。

### ARM SDK 的 glibc 兼容性

当前活动的 `sdk/aarch64` 是海康重新提供的 HCUSBSDK 2.6.2.15。`libHCUSBSDK.so`、
`libhpr.so`、厂家 `libusb` 和 `libuvc.so` 均只要求 GLIBC 2.17，可以运行在 Orin
Ubuntu 20.04 的 glibc 2.31 上。旧的 GLIBC 2.34 包已移至
`sdk/archive/aarch64-2.6.0.3-glibc2.34-incompatible/`，不得用于构建。

在 Orin 上可这样复核：

```bash
getconf GNU_LIBC_VERSION
for library in sdk/aarch64/lib/*.so; do
  echo "$library"
  readelf --version-info "$library" | grep -o 'GLIBC_[0-9.]\+' | sort -Vu
done
```

输出最高应为 `GLIBC_2.17`。CMake 也会扫描全部厂家运行库并在发现 ABI 不兼容时提前
停止。不要把 `sdk/archive/` 传给 `HCUSBSDK_ROOT`。

执行命令前，先按目标机器人实际情况替换本文中的示例值：

| 示例值 | 需要替换为 |
| --- | --- |
| `robot` | 目标机上运行 Driver 的普通用户及其主目录名 |
| `ROBOT_IP` | 目标机 IP 或可解析主机名 |
| `F10615613` | 实际相机序列号；这是当前已验证设备的序列号 |
| `/data/hikvision` | 目标机上的 Driver/SDK 根目录 |
| `/home/robot/robot_config/tm56_calibration.yaml` | 实际 640×512 相机内参文件路径 |

## 1. 部署原则

推荐在每台目标机上从源码原生构建，不要把 x86_64 的 `build/`、`devel/` 或 `install/`
复制到 Orin。CMake 会从目标处理器自动选择 SDK，并校验 `libHCUSBSDK.so` 的 ELF 架构。

迁移时只需要以下内容：

```text
hikvision/
├── sdk/
│   ├── x86_64/{include,lib,doc,demo}/
│   └── aarch64/{include,lib,doc,demo}/
└── ros_ws/
    └── src/
        ├── CMakeLists.txt         # Catkin workspace 顶层链接
        └── hik_tm56_driver/
```

不需要迁移：

- `ros_ws/build/`
- `ros_ws/devel/`
- `ros_ws/install/`
- 测试录像、TSEQ 会话和其他大体积采集数据
- 开发机的 `~/.ros/log/`

厂家 SDK 二进制和文档受厂家许可证约束。对外分发或制作系统镜像前，应确认
`sdk/x86_64/lib/LICENSE`、SDK `doc/` 内许可文件等条款。

## 2. 推荐目录

本文使用下面的目标机示例路径：

```text
/data/hikvision/
```

默认目录结构保持不变时无需传 `HCUSBSDK_ROOT`。安装空间会带上当前架构的运行库并使用
相对 rpath，因此整个 `install/` 空间可以整体移动，但仍建议在目标机从源码构建。

建议以版本目录保存发布版本，例如：

```text
/data/
├── hikvision_release_20260721/
└── current -> hikvision_release_20260721
```

切换版本时保留上一个完整目录，便于回滚。

## 3. 从开发机传输文件

### 3.1 推荐：传输最小源码集合

在目标机创建普通用户可写目录：

```bash
mkdir -p /data/hikvision
```

向 Orin 只传 ARM SDK 和 ROS 源码；向 x86 机器把命令中的 `aarch64` 换成 `x86_64`。
下面不会带上旧机器的 `build/`、`devel/`、`install/` 和大体积测试会话：

```bash
cd /home/ren/ws/hikvision
tar -czf /tmp/hik_tm56_driver_source.tar.gz \
  README.md sdk/aarch64 ros_ws/src ros_ws/.catkin_workspace
scp /tmp/hik_tm56_driver_source.tar.gz robot@ROBOT_IP:/tmp/
```

然后在目标机解包：

```bash
mkdir -p /data/hikvision
tar -xzf /tmp/hik_tm56_driver_source.tar.gz \
  -C /data/hikvision
```

传输后确认：

```bash
test -f /data/hikvision/sdk/aarch64/include/HCUsbSDK.h
test -f /data/hikvision/sdk/aarch64/lib/libHCUSBSDK.so
test -f /data/hikvision/ros_ws/src/hik_tm56_driver/package.xml
file /data/hikvision/sdk/aarch64/lib/libHCUSBSDK.so
```

若 `ros_ws/src/CMakeLists.txt` 没有随压缩包保留下来，在目标机补建 Catkin 工作空间入口：

```bash
source /opt/ros/noetic/setup.bash
cd /data/hikvision/ros_ws/src
test -e CMakeLists.txt || catkin_init_workspace
```

### 3.2 不推荐：直接复制 install 空间

只有下面条件全部满足时，才可以考虑复制已经生成的 `install/`：

- 源机和目标机 CPU 架构、Ubuntu、ROS 和 C++ ABI 全部一致；
- ROS Noetic 安装方式和 ABI 一致；
- install 空间中已包含正确架构的 SDK 运行库；
- 目标机具备全部 ROS 和系统运行依赖；
- 已使用 `ldd` 和真机验证。

即使满足这些条件，现场排错也比目标机重新构建困难，因此正式机器人仍推荐源码构建。

## 4. 安装目标机依赖

### 4.1 ROS 环境

目标机需要完整可用的 ROS Noetic。若已经安装 ROS Noetic，可先检查：

```bash
test -f /opt/ros/noetic/setup.bash
source /opt/ros/noetic/setup.bash
rosversion -d
```

期望输出 `noetic`。

### 4.2 构建和运行依赖

在能访问 Ubuntu/ROS 软件源的环境中安装：

```bash
sudo apt update
sudo apt install -y \
  build-essential \
  cmake \
  python3-empy \
  python3-nose \
  python3-yaml \
  python3-tk \
  ros-noetic-catkin \
  ros-noetic-camera-info-manager \
  ros-noetic-diagnostic-updater \
  ros-noetic-image-transport \
  ros-noetic-message-generation \
  ros-noetic-message-runtime \
  ros-noetic-roscpp \
  ros-noetic-rospy \
  ros-noetic-sensor-msgs \
  ros-noetic-std-srvs
```

`python3-tk` 只用于现场 ROS 预览窗口。没有桌面的机器人仍可安装它，也可以不运行预览。

如果目标机使用 `rosdep` 管理依赖，可在工作空间执行：

```bash
source /opt/ros/noetic/setup.bash
cd /data/hikvision/ros_ws
rosdep install --from-paths src --ignore-src --rosdistro noetic -r -y
```

厂家 HCUSBSDK 不由 `rosdep` 安装，仍需按前文复制。

### 4.3 Conda 注意事项

ROS Noetic 使用 Ubuntu 20.04 的系统 Python 3.8。开发机曾出现 Conda Python 3.14
抢占 Catkin 的情况，因此部署构建必须显式指定：

```bash
-DPYTHON_EXECUTABLE=/usr/bin/python3
```

若目标机启用了 Conda，建议先执行 `conda deactivate`。不要用 Conda Python 构建或运行
ROS Noetic 的 Python 工具。

## 5. 配置 USB 永久权限

不要使用 `chmod` 修改 `/dev/bus/usb/BBB/DDD`。USB bus/device 编号在重插后会变化。

创建规则文件：

```bash
sudo tee /etc/udev/rules.d/99-hikvision-tm56.rules >/dev/null <<'EOF'
SUBSYSTEM=="usb", ATTR{idVendor}=="2bdf", ATTR{idProduct}=="0102", MODE="0660", GROUP="plugdev", TAG+="uaccess"
EOF
```

确保运行驱动的用户属于 `plugdev`：

```bash
sudo usermod -aG plugdev <user>
sudo udevadm control --reload-rules
sudo udevadm trigger
```

然后注销并重新登录用户，或重启机器人，再重新插拔相机。

检查设备和权限：

```bash
lsusb -d 2bdf:0102
id robot
```

期望 `lsusb` 能看到海康设备，`<user>` 用户属于 `plugdev`。部署完成后不要使用 root 运行
Driver 来掩盖权限问题。

## 6. 在目标机编译和安装

先确认使用活动的 `sdk/aarch64`。CMake 会扫描全部厂家 `.so` 的版本需求，不兼容时在
配置阶段直接停止。随后它会根据目标处理器自动选择 SDK；
`uname -m` 在 Orin 上应为 `aarch64`，在开发机上应为 `x86_64`：

```bash
cd /data/hikvision/ros_ws
source /opt/ros/noetic/setup.bash
uname -m

# 旧 ARM SDK 曾留下失败的链接产物；切换到 2.6.2.15 后做一次干净构建。
rm -rf build devel install

catkin_make \
  -DPYTHON_EXECUTABLE=/usr/bin/python3 \
  -DCMAKE_BUILD_TYPE=RelWithDebInfo

catkin_make install \
  -DPYTHON_EXECUTABLE=/usr/bin/python3
```

配置输出必须显示正确组合，例如 Orin 为 `target=aarch64, SDK arch=aarch64`，库目录为
`.../sdk/aarch64/lib`。如使用厂家原始目录而未做本仓库的规范化重组，
可显式传 `HCUSBSDK_INCLUDE_DIR` 和 `HCUSBSDK_LIBRARY_DIR`。不要用
`HCUSBSDK_ARCH=aarch64` 在 x86 主机上伪装原生构建；跨平台产物不能混用。

检查包和动态依赖：

```bash
source /opt/ros/noetic/setup.bash
source /data/hikvision/ros_ws/install/setup.bash

rospack find hik_tm56_driver
ldd /data/hikvision/ros_ws/install/lib/hik_tm56_driver/hik_tm56_node
file /data/hikvision/ros_ws/install/lib/hik_tm56_driver/hik_tm56_node
```

`ldd` 输出中不能出现 `not found`。尤其确认以下库能够解析：

- `libhik_tm56_sdk.so`
- `libHCUSBSDK.so`
- `libhpr.so`
- ROS `libroscpp.so`

如果只是开发调试，也可以 source `devel/setup.bash`；机器人正式运行建议使用
`install/setup.bash`。

## 7. 配置机器人参数

默认参数文件为：

```text
ros_ws/src/hik_tm56_driver/config/default.yaml
```

正式机器人建议复制为机器人自己的配置文件，例如：

```text
/home/robot/robot_config/tm56.yaml
```

推荐配置：

```yaml
serial: "F10615613"
frame_id: thermal_camera_optical_frame
camera_name: thermal_camera
camera_info_url: "file:///home/robot/robot_config/tm56_calibration.yaml"
resolution: "640x512"

sdk_library_path: ""

publish_temperature: true
publish_visual: true
publish_temperature_raw: false

queue_capacity: 8
topic_queue_size: 2
reconnect_interval: 2.0
frame_timeout: 2.0
command_timeout: 2.0
```

说明：

- 必须填写序列号，避免以后接入第二台海康设备时选错相机；
- 上层算法固定消费 `temperature/image_raw`，不要消费厂家原始 Topic；
- `publish_temperature_raw` 保持关闭，除非正在排查厂家原始值；
- `resolution` 可选 `640x512`（默认原生）、`320x256`、`160x128`；这是 ROS
  输出缩小档位，相机传感器和 USB 测温复合码流始终是 640×512；
- 不需要显示画面且带宽紧张时可关闭 `publish_visual`；
- Driver 启动时只读测温配置，不会自动写相机；
- `sdk_library_path` 保持为空即可使用构建/安装时选中的平台 SDK；
- `set_thermometry` 可能修改设备持久参数，只能由明确的运维操作调用。

ROS 1 没有认证和授权机制。部署网络应是可信机器人网络，不要把 ROS Master 和
`set_thermometry` Service 暴露到互联网或不可信局域网。

## 8. 相机标定和 TF

如果没有标定文件，Driver 仍能发布图像，但会提示 calibration file not found，
`CameraInfo` 中不会有可用于几何投影的有效内参。

正式上线前应完成 640×512 内参标定，并把文件放到目标机持久路径，例如：

```text
/home/robot/robot_config/tm56_calibration.yaml
```

启动时传入：

```bash
camera_info_url:=file:///home/robot/robot_config/tm56_calibration.yaml
```

Driver 只填写 `thermal_camera_optical_frame`。相机相对机器人底盘/云台的外参应写进
机器人的 URDF，并由 `robot_state_publisher` 发布。不要让 Driver 和机器人 URDF 重复
发布同一条 TF。

多传感器融合时还要保证机器人系统时钟正确。Driver 使用主机收到 SDK 回调时的 ROS
时间作为帧时间戳；多机部署应使用 chrony/NTP/PTP 等方式同步计算机时钟。

## 9. 首次启动

推荐先在前台启动，观察日志：

```bash
source /opt/ros/noetic/setup.bash
source /data/hikvision/ros_ws/install/setup.bash

roslaunch hik_tm56_driver hik_tm56.launch \
  serial:=F10615613 \
  config:=/home/robot/robot_config/tm56.yaml \
  resolution:=640x512 \
  camera_info_url:=file:///home/robot/robot_config/tm56_calibration.yaml
```

厂家 SDK 可能输出以下噪声日志：

- `unsupported descriptor subtype VS_COLORFORMAT`
- `attempt to claim already-claimed interface`
- `pAdapter...` / `GetIpList...`

这些文本单独出现不代表失败。应以 Topic、帧率和 diagnostics 为准。

## 10. 部署验收

### 10.1 自动契约验证

保持 Driver 运行，在另一个终端执行：

```bash
source /opt/ros/noetic/setup.bash
source /data/hikvision/ros_ws/install/setup.bash
rosrun hik_tm56_driver verify_topics.py
```

该工具会验证至少 3 个连续同步帧：

- 温度图尺寸与 `resolution` 档位一致，编码为 `32FC1`；
- 可见图尺寸与 `resolution` 档位一致，编码为 `bgr8`；
- `CameraInfo` 尺寸正确；
- 三者 `stamp`、`seq`、`frame_id` 完全一致；
- seq 连续；
- payload 长度正确；
- 抽样温度为有限且合理的摄氏度值。

### 10.2 帧率和参数回读

```bash
rostopic hz /thermal_camera/temperature/image_raw
rosservice call /thermal_camera/get_thermometry
```

正常稳态帧率应约为 30 Hz。当前已验证设备的只读回读示例为：

- range：2，低温档；
- emissivity：0.95；
- distance：2.0 m；
- environment correction：启用，24.5 °C。

这些只是当前设备状态，不应在新机器人上未经确认自动写回。

### 10.3 diagnostics

```bash
rostopic echo /diagnostics
```

稳定运行至少 5 秒后，期望：

- `message: streaming normally`
- `connected: True`
- `measured valid fps` 在约 29～31 Hz
- `queue drops: 0`
- `invalid frame magic: 0`
- `processing errors: 0`
- `last error` 为空

启动或停止边界偶尔可能出现少量尺寸无效回调。累计计数会保留，但只要之后稳定取流，
diagnostics 的健康等级会在最近异常窗口结束后恢复为 OK。若计数在稳态持续增加，必须排查。

### 10.4 断线恢复验收

上线前必须人工完成一次真实拔插测试：

1. Driver 正常运行时拔掉相机；
2. 确认 `/diagnostics` 进入 ERROR，节点进程没有退出；
3. 重新插入同一序列号相机；
4. 确认约一个重试周期后恢复 `streaming normally`；
5. 再运行一次 `verify_topics.py`；
6. 确认算法节点没有因为 Driver 重连而崩溃。

不要通过系统 USB unbind 在无人值守机器上模拟拔插。

### 10.5 稳定性测试

建议机器人交付前至少连续运行 8 小时，并记录 diagnostics。验收重点：

- 节点没有崩溃或异常重启；
- 帧率长期接近 30 Hz；
- queue drop 不增长；
- invalid/processing error 不持续增长；
- 内存占用没有持续增长；
- 相机短暂断线后可以恢复；
- 上层算法在 ROS Topic 重连后继续工作。

## 11. 现场预览

有桌面环境时，可启动 Driver 和 ROS 预览：

```bash
roslaunch hik_tm56_driver tm56_preview.launch serial:=F10615613
```

已经有 Driver 在运行时，只启动订阅端：

```bash
roslaunch hik_tm56_driver tm56_preview.launch start_driver:=false
```

机器人后台服务不要启动预览窗口。预览只是 ROS 订阅者，不加载厂家 SDK，也不负责录像。

## 12. 接入机器人总 launch

推荐让机器人的总 bringup 管理 Driver，而不是让每个功能各自启动 roscore。例如：

```xml
<include file="$(find hik_tm56_driver)/launch/hik_tm56.launch">
  <arg name="node_name" value="thermal_camera"/>
  <arg name="serial" value="F10615613"/>
  <arg name="config" value="/home/robot/robot_config/tm56.yaml"/>
  <arg name="camera_info_url"
       value="file:///home/robot/robot_config/tm56_calibration.yaml"/>
</include>
```

上层巡检、高温预警和热点算法只订阅：

```text
/thermal_camera/temperature/image_raw
/thermal_camera/camera_info
```

需要显示或视觉融合时再订阅 `/thermal_camera/image_raw`。不要让算法 include 海康头文件或
调用海康 Service，这样未来替换机芯时只需更换 Driver。

## 13. systemd 开机自启（独立部署时可选）

如果机器人已有统一 bringup/systemd，请将 Driver 加入现有启动体系，不要重复创建服务。

独立运行时可创建 `/etc/systemd/system/hik-tm56-driver.service`：

```ini
[Unit]
Description=Hikvision TM56 ROS thermal camera driver
After=network-online.target
Wants=network-online.target

[Service]
Type=simple
User=robot
Group=robot
SupplementaryGroups=plugdev
WorkingDirectory=/data/hikvision/ros_ws
Environment=ROS_MASTER_URI=http://127.0.0.1:11311
ExecStart=/bin/bash -lc 'source /opt/ros/noetic/setup.bash && source /data/hikvision/ros_ws/install/setup.bash && exec roslaunch hik_tm56_driver hik_tm56.launch serial:=F10615613 config:=/home/robot/robot_config/tm56.yaml camera_info_url:=file:///home/robot/robot_config/tm56_calibration.yaml'
Restart=on-failure
RestartSec=3
KillSignal=SIGINT
TimeoutStopSec=15

[Install]
WantedBy=multi-user.target
```

示例假定运行用户和主组都叫 `robot`。若实际主组名称不同，请修改 `Group=`；也可以删掉
该行，让 systemd 使用该用户的默认主组。`SupplementaryGroups=plugdev` 应保留。

安装并启动：

```bash
sudo systemctl daemon-reload
sudo systemctl enable hik-tm56-driver.service
sudo systemctl start hik-tm56-driver.service
systemctl status hik-tm56-driver.service
journalctl -u hik-tm56-driver.service -f
```

停止时必须让 systemd 发送 SIGINT 并等待正常清理。不要用 `kill -9`，否则 SDK 通道和
USB 接口可能来不及释放。

## 14. 多机 ROS 网络与带宽

如果 ROS Master 和 Driver 不在同一台机器，需在各机设置稳定可解析的地址：

```bash
export ROS_MASTER_URI=http://ROS_MASTER_IP:11311
export ROS_IP=THIS_MACHINE_IP
```

确认两台机器可以双向访问对方地址和 ROS 动态端口。ROS 1 通信没有加密和认证，建议放在
隔离的机器人局域网/VLAN 内。

数据量很大：

- `32FC1` 温度图约 39 MB/s；
- `bgr8` 可见图约 29.5 MB/s；
- 两者合计约 68.5 MB/s，尚未计算 ROS/TCP 开销。

因此推荐把 Driver 和实时算法部署在同一台机器人计算机。不要默认通过 Wi-Fi 转发全部
原始 Topic。远程监控只订阅必要 Topic，必要时关闭可见图或另外设计降采样/压缩监控流。
不要对温度 `32FC1` Topic 误用按深度图语义设计的 `compressedDepth`。

## 15. rosbag 与数据留存

需要和里程计、激光雷达、告警结果同步时使用 rosbag。只记录需要的 Topic，例如：

```bash
rosbag record \
  /thermal_camera/temperature/image_raw \
  /thermal_camera/camera_info \
  /diagnostics
```

若同时记录可见图，数据增长会明显加快。长时间热成像测试仍可使用现有 TSEQ 工具保存更
紧凑的温度序列，但 TSEQ 录制不应耦合回 Driver Node。

## 16. 常见故障

### 16.1 `no matching Hikvision thermal device found`

依次检查：

```bash
lsusb -d 2bdf:0102
id
rosparam get /thermal_camera/serial
```

检查 USB 连接、udev 权限和配置中的序列号。Driver 会持续自动重试，不需要反复手动重启。

### 16.2 `USB_GetDeviceCount()` 为 0

除 USB 权限外，还要确认所选 SDK 的 `lib/` 完整。x86_64 SDK 需要配置七项加载路径；
aarch64 厂家包只带 `libusb` 和 `libuvc`，Driver 会按平台配置实际存在的依赖。仅设置
普通 rpath 并不等价于 `USB_SetSDKLocalCfg`。

检查配置：

```bash
rosparam get /thermal_camera/sdk_library_path
```

它通常应为空并使用自动选择的目录；显式设置时必须指向当前架构 SDK 的 `lib/`。

### 16.3 动态库 `not found`

执行：

```bash
ldd /data/hikvision/ros_ws/install/lib/hik_tm56_driver/hik_tm56_node
file /data/hikvision/ros_ws/install/lib/hik_tm56_driver/sdk/libHCUSBSDK.so
```

如果出现 `wrong ELF class`、`file in wrong format` 或 `skipping incompatible`，说明混入
了另一架构的 SDK 或旧构建缓存；删除该目标机自己的 Catkin 构建空间后重新原生构建。
不要把厂家 `.so` 全局复制到 `/usr/lib` 来掩盖目录或架构错误。

### 16.4 Catkin 找不到 `empy` 或 `yaml`

通常是 Conda Python 抢占。确认：

```bash
/usr/bin/python3 -c 'import em, yaml; print("system Python OK")'
```

然后使用 `-DPYTHON_EXECUTABLE=/usr/bin/python3` 重新构建。

### 16.5 `USB_SET_SRC_STREAM_TYPE` error 21

该 Linux SDK 路径上属于已知“未实现”返回，Driver 会保留告警并继续使用已验证的
`USB_SET_VIDEO_PARAM` 和 YUY2 回调配置。只要 Topic 正常、约 30 Hz，就不应把 error 21
单独当作致命故障。

### 16.6 diagnostics 持续 WARN/ERROR

重点查看：

- valid frame age；
- measured valid fps；
- queue drops；
- invalid frame sizes/magic；
- processing errors；
- last error。

queue drop 持续增长通常说明 CPU、内存带宽或下游订阅负载不足。先关闭不需要的可见图、
原始温度 Topic和录像，再排查系统负载。

### 16.7 calibration file not found

这不会阻断取流，但几何算法没有可靠内参。检查 `camera_info_url` 使用绝对 `file:///`
路径，且 systemd 的 `robot` 用户有读取权限。

### 16.8 多个进程争抢相机

同一台 TM56 只应由一个 Driver/采集程序占用。不要同时运行：

- `hik_tm56_node`
- 旧的 `hik_tm56_capture`
- 厂家 USB Demo
- 旧的非 ROS 实时预览后端

ROS 预览脚本可以和 Driver 同时运行，因为它只是 Topic 订阅者。

## 17. 升级与回滚

升级前记录：

- Driver 源码版本或提交号；
- HCUSBSDK 版本；
- 配置文件和相机标定文件；
- 相机序列号；
- `get_thermometry` 回读；
- 当前验收结果。

升级流程：

1. 在新版本目录重新构建，不覆盖当前目录；
2. 前台执行本文第 10 节全部验收；
3. 停止旧服务；
4. 修改机器人 bringup 或 `current` 链接；
5. 启动新版本并观察 diagnostics；
6. 若失败，停止新版本并恢复旧目录/旧链接。

不要在升级 Driver 时顺便写入测温参数或升级相机固件。软件部署和设备持久配置变更应分成
两个独立、可审计的操作。

## 18. 最终交付检查表

- [ ] 目标机为 Ubuntu 20.04 x86_64 或 Orin aarch64，ROS Noetic 正常
- [ ] `file libHCUSBSDK.so` 与目标架构一致，使用 x86_64 2.6.0.3 或 ARM 2.6.2.15
- [ ] udev 规则已安装，Driver 使用普通用户运行
- [ ] Catkin 使用 `/usr/bin/python3` 构建通过
- [ ] `catkin_make install` 成功，`ldd` 无 `not found`
- [ ] 固定了相机序列号和 `frame_id`
- [ ] 相机内参文件和机器人 URDF/TF 已部署
- [ ] `verify_topics.py` 通过
- [ ] 温度 Topic 稳态约 30 Hz
- [ ] diagnostics 稳态为 OK，丢帧和处理错误不增长
- [ ] 测温配置只读回读已留档，没有在启动时写设备
- [ ] 人工拔插后能够自动恢复
- [ ] 至少 8 小时稳定性测试通过
- [ ] 上层巡检/高温预警只依赖稳定 ROS Topic
- [ ] systemd 或机器人总 bringup 能正常启动和 SIGINT 停止
- [ ] 保留上一版本，可以快速回滚
