# Hikvision TM56 workspace

This repository keeps architecture-independent code separate from the two
vendor SDK builds:

```text
.
├── ros_ws/                 # ROS 1 Noetic driver; shared by both platforms
├── sdk/
│   ├── x86_64/             # HCUSBSDK 2.6.0.3 for desktop Linux
│   └── aarch64/            # HCUSBSDK 2.6.2.15 for NVIDIA Orin/ARM64
└── tm56_tool/              # Standalone capture, replay, and analysis tools
```

Both SDK directories use the same normalized layout: `include/`, `lib/`,
`doc/`, and `demo/`. Do not mix shared libraries between them.

The active aarch64 SDK requires only GLIBC 2.17 and is compatible with the Orin
Ubuntu 20.04 userland (glibc 2.31). The former ARM SDK requiring GLIBC 2.34 is
not published and must not be used for builds. CMake checks both ELF
architecture and GLIBC requirements before compiling.

The ROS package selects `sdk/x86_64` or `sdk/aarch64` from the target processor
at configure time. See
[`ros_ws/src/hik_tm56_driver/README.md`](ros_ws/src/hik_tm56_driver/README.md)
for build commands and
[`docs/DEPLOYMENT_ZH.md`](ros_ws/src/hik_tm56_driver/docs/DEPLOYMENT_ZH.md) for
deployment and acceptance checks.

## Clone and build

```bash
git clone https://github.com/123jisi/hikvision.git
cd hikvision/ros_ws
source /opt/ros/noetic/setup.bash

catkin_make \
  -DPYTHON_EXECUTABLE=/usr/bin/python3 \
  -DCMAKE_BUILD_TYPE=RelWithDebInfo

catkin_make install \
  -DPYTHON_EXECUTABLE=/usr/bin/python3
```

No architecture flag is normally needed. CMake selects the bundled SDK and
checks its ELF machine type and GLIBC requirements before compiling.

## Licensing

The ROS driver source is licensed under the BSD-3-Clause license in
`ros_ws/src/hik_tm56_driver/LICENSE`. Hikvision SDK headers, libraries,
documentation, demos, and their bundled third-party components retain their
respective vendor and third-party terms; the driver license does not relicense
those files.
