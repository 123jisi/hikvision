# TM56 标准化采集与离线评测工具

该工具严格分为两个阶段：

1. `hik_tm56_capture` 使用海康 HCUSBSDK 采集 TM56UT 码流 8，并写出标准测试会话。
2. `offline/` 只读取标准会话，负责回放、ROI 查看、指标计算和多次测试对比。

离线程序不加载海康 SDK。以后更换厂家时，只需重新实现能够写出
`temperature.tseq` 和 `manifest.json` 的采集程序。

## 构建

在 SDK 根目录执行：

```bash
cd tm56_tool
make
```

生成 `bin/hik_tm56_capture` 和 `bin/hik_tm56_live`。程序通过相对 rpath 加载仓库自带的
`sdk/<当前架构>/lib/libHCUSBSDK.so`，并在 `USB_Init` 前自动把 SDK 自带的
libusb、libuvc、OpenSSL 等依赖的绝对路径传给 HCUSBSDK。通常不需要设置
`LD_LIBRARY_PATH` 或从 SDK 库目录启动程序。如果目录结构发生变化，
可通过 `--sdk-lib-dir /绝对路径/lib` 指定依赖目录。Makefile 会根据 `uname -m`
选择 `sdk/x86_64` 或 `sdk/aarch64`。

## 实时预览（不录像）

在 SDK 根目录直接运行：

```bash
python3 tm56_tool/live_preview.py
```

程序会自动构建轻量取流后端并打开 640×512 实时窗口，显示厂家 YUYV 画面以及
全画面最低、中心和最高温度。关闭窗口或按 `Esc` / `Q` 即停止取流；预览过程不会
创建测试会话或写录像。枚举到多台热成像设备时可加 `--serial 设备序列号`，窗口
默认刷新 15 fps，可用 `--fps 30` 调整。

## 阶段一：采集

首次测试建议不修改机芯中已保存的测温参数：

```bash
bin/hik_tm56_capture \
  --output sessions/TM56_test_001 \
  --duration 60
```

`--save-vendor-stream` 用于排查厂家帧布局，正常标准测试不必开启。TM56 在 30 fps
下，标准温度和 YUYV 各约 1.18 GB/分钟；同时开启完整厂家帧保存后，总量约为
4.5 GB/分钟。请在长时间测试前确认磁盘空间。

如果枚举到多个热成像设备，使用：

```bash
bin/hik_tm56_capture --serial 设备序列号 --output sessions/TM56_test_001
```

只有明确需要统一写入测温参数时才使用以下选项。TM56 手册说明这些参数可能
在重启后继续保存：

```bash
bin/hik_tm56_capture \
  --output sessions/TM56_60C_001 \
  --duration 60 \
  --apply-thermometry \
  --range low \
  --emissivity 0.97 \
  --distance-m 1.0 \
  --environment-c 25.0
```

正常结束后，`capture/manifest.json` 的 `state` 为 `complete`。使用 Ctrl-C
停止可以正常关闭 SDK 通道并排空写盘队列。直接断电或杀进程可能留下不完整的最后一帧，
离线读取器会拒绝该文件并报告错误。

采集前请把 `config/test_definition.example.json` 复制到会话的 `annotations/`
并填写测试条件。采集程序不会进行滤波、自动增强、ROI 分析或效果评分。

## 阶段二：离线查看

依赖 Python 3 标准库和 Tk：

```bash
python3 offline/viewer.py sessions/TM56_test_001
```

功能包括播放、暂停、逐帧、固定/自动色标、鼠标点温、矩形 ROI 统计和 ROI
最低/平均/最高温度曲线。自动色标仅用于查看；横向比较时应关闭自动色标，并让所有
会话使用相同上下限。

## 离线评测

对黑体区域进行评测：

```bash
python3 offline/analyze.py sessions/TM56_test_001 \
  --roi 220,160,200,160 \
  --reference-temp 60 \
  --name blackbody_60C
```

输出写入 `analysis/blackbody_60C/`，包括：

- 每帧 ROI 最低、最高、平均温和空间标准差
- 实测帧率和数据缺口标记
- 时间噪声、空间不均匀性和漂移速度
- 有参考温度时的偏差、MAE、RMSE 和最大绝对误差

长录像可以使用 `--sample-step 10` 每十帧分析一次。原始采集文件不会被修改。

比较多个独立评测结果：

```bash
python3 offline/compare.py \
  sessions/TM56_A/analysis/blackbody_60C/metrics.json \
  sessions/TM56_B/analysis/blackbody_60C/metrics.json \
  --output comparison_60C
```

生成 `comparison_60C.csv` 和 `comparison_60C.html`。

## 无硬件验证离线流程

```bash
python3 offline/generate_demo_session.py /tmp/tm56_demo
python3 offline/viewer.py /tmp/tm56_demo
python3 offline/analyze.py /tmp/tm56_demo --roi 40,30,80,60 --name demo
```

## 当前海康适配假设

- 设备为 TM56UT，传感器分辨率 640×512、30 fps。
- 使用码流 8：4640 字节 HEAD + 640×512×2 字节 MT + 640×512×2 字节 YUYV。
- SDK UVC 描述符配置为 YUY2、80×8221、30 fps。
- 部分 Linux HCUSBSDK 对 `USB_SET_SRC_STREAM_TYPE` 返回错误 21（平台未实现）；
  采集器会保留 `USB_SET_VIDEO_PARAM` 和回调中的 YUY2 配置并继续取流。
- MT 是小端 uint16，摄氏温度为 `raw / 64 - 50`。
- 完整厂家帧大小为 1,315,360 字节，头魔数为 `0x70827773`。

若实际固件返回不同帧长，采集器会计入 `invalid_frame_sizes` 而不会猜测解析。
应先核对该固件对应的协议/快速开发指南，再增加显式布局支持。

完整标准格式见 [docs/TSEQ_FORMAT.md](docs/TSEQ_FORMAT.md)。
