#include "HCUsbSDK.h"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <condition_variable>
#include <csignal>
#include <cstdint>
#include <cstring>
#include <filesystem>
#include <iostream>
#include <mutex>
#include <stdexcept>
#include <string>
#include <thread>
#include <vector>

#include <cerrno>
#include <unistd.h>

namespace fs = std::filesystem;
using Clock = std::chrono::steady_clock;

namespace {

constexpr std::uint32_t kWidth = 640;
constexpr std::uint32_t kHeight = 512;
constexpr std::size_t kHeaderBytes = 4640;
constexpr std::size_t kPlaneBytes = kWidth * kHeight * 2U;
constexpr std::size_t kExpectedBytes = kHeaderBytes + kPlaneBytes * 2U;
constexpr std::uint32_t kVendorMagic = 0x70827773U;
constexpr std::size_t kWireHeaderBytes = 32;

std::atomic<bool> g_stop{false};

void signal_handler(int) { g_stop.store(true); }

std::uint32_t read_le32(const std::uint8_t* p) {
    return static_cast<std::uint32_t>(p[0]) |
           (static_cast<std::uint32_t>(p[1]) << 8U) |
           (static_cast<std::uint32_t>(p[2]) << 16U) |
           (static_cast<std::uint32_t>(p[3]) << 24U);
}

void put_le16(std::uint8_t* p, std::uint16_t value) {
    p[0] = static_cast<std::uint8_t>(value);
    p[1] = static_cast<std::uint8_t>(value >> 8U);
}

void put_le32(std::uint8_t* p, std::uint32_t value) {
    p[0] = static_cast<std::uint8_t>(value);
    p[1] = static_cast<std::uint8_t>(value >> 8U);
    p[2] = static_cast<std::uint8_t>(value >> 16U);
    p[3] = static_cast<std::uint8_t>(value >> 24U);
}

std::string safe_cstr(const char* p, std::size_t n) {
    return std::string(p, std::find(p, p + n, '\0'));
}

void check_sdk(bool ok, const std::string& action) {
    if (ok) return;
    const auto code = USB_GetLastError();
    const char* message = USB_GetErrorMsg(code);
    throw std::runtime_error(action + " failed: " + std::to_string(code) + " " +
                             (message ? message : ""));
}

struct Options {
    fs::path sdk_lib_dir;
    std::string serial;
    double display_fps = 15.0;
    int output_fd = STDOUT_FILENO;
};

void usage(const char* argv0) {
    std::cerr << "Usage: " << argv0 << " [--serial SERIAL] [--fps 1..30] "
              << "[--sdk-lib-dir DIR]\n";
}

Options parse_options(int argc, char** argv) {
    Options options;
    for (int i = 1; i < argc; ++i) {
        const std::string arg = argv[i];
        auto value = [&](const char* name) -> std::string {
            if (++i >= argc) throw std::runtime_error(std::string("missing value for ") + name);
            return argv[i];
        };
        if (arg == "--serial") options.serial = value("--serial");
        else if (arg == "--fps") options.display_fps = std::stod(value("--fps"));
        else if (arg == "--sdk-lib-dir") options.sdk_lib_dir = value("--sdk-lib-dir");
        else if (arg == "--output-fd") options.output_fd = std::stoi(value("--output-fd"));
        else if (arg == "--help" || arg == "-h") {
            usage(argv[0]);
            std::exit(0);
        } else {
            throw std::runtime_error("unknown argument: " + arg);
        }
    }
    if (options.display_fps < 1.0 || options.display_fps > 30.0) {
        throw std::runtime_error("--fps must be between 1 and 30");
    }
    if (options.output_fd < 0) throw std::runtime_error("--output-fd must not be negative");
    return options;
}

fs::path default_sdk_lib_dir() {
    std::error_code error;
    const fs::path executable = fs::read_symlink("/proc/self/exe", error);
    if (error) throw std::runtime_error("cannot resolve /proc/self/exe: " + error.message());
    return fs::weakly_canonical(executable.parent_path() / "../../sdk" /
                                HIK_TM56_SDK_ARCH / "lib");
}

void configure_sdk_load_paths(const fs::path& requested_dir) {
    const fs::path directory = requested_dir.empty() ? default_sdk_lib_dir()
                                                     : fs::absolute(requested_dir);
    struct LoadPathEntry { USB_DLL_TYPE type; const char* filename; bool common; };
    const LoadPathEntry libraries[] = {
        {ENUM_DLL_LIBUSB_PATH, "libusb-1.0.so", true},
        {ENUM_DLL_LIBUVC_PATH, "libuvc.so", true},
        {ENUM_DLL_SSL_PATH, "libssl.so", false},
        {ENUM_DLL_CRYPTO_PATH, "libcrypto.so", false},
        {ENUM_DLL_SYSTEMTRANSFORM_PATH, "libSystemTransform.so", false},
        {ENUM_DLL_PLAYCTRL_PATH, "libPlayCtrl.so", false},
        {ENUM_DLL_FORMATCONVERSION_PATH, "libFormatConversion.so", false},
    };
    for (const auto& item : libraries) {
        const fs::path library = fs::weakly_canonical(directory / item.filename);
        if (!fs::is_regular_file(library)) {
            if (item.common || HIK_TM56_REQUIRE_AUXILIARY_LOAD_PATHS) {
                throw std::runtime_error("HCUSBSDK dependency not found: " + library.string());
            }
            continue;
        }
        const std::string value = library.string();
        if (value.size() >= MAX_FILE_PATH_LEN) {
            throw std::runtime_error("HCUSBSDK dependency path is too long");
        }
        USB_LOCAL_LOAD_PATH config{};
        config.emType = item.type;
        std::memcpy(config.byLoadPath, value.c_str(), value.size() + 1);
        check_sdk(USB_SetSDKLocalCfg(ENUM_LOCAL_CFG_TYPE_LOAD_PATH, &config),
                  "USB_SetSDKLocalCfg(" + value + ")");
    }
}

USB_DEVICE_INFO select_device(const Options& options) {
    const LONG count = USB_GetDeviceCount();
    if (count <= 0) throw std::runtime_error("no USB SDK devices found");
    std::vector<USB_DEVICE_INFO> devices(static_cast<std::size_t>(count));
    for (auto& device : devices) device.dwSize = sizeof(device);
    check_sdk(USB_EnumDevices(static_cast<DWORD>(count), devices.data()), "USB_EnumDevices");
    for (const auto& device : devices) {
        const std::string serial = safe_cstr(device.szSerialNumber, sizeof(device.szSerialNumber));
        std::cerr << "device: " << safe_cstr(device.szDeviceName, sizeof(device.szDeviceName))
                  << " serial=" << serial << " protocol="
                  << static_cast<int>(device.byProtocolType) << '\n';
        const bool serial_ok = options.serial.empty() || serial == options.serial;
        if (serial_ok && (device.byProtocolType == 3 || device.byProtocolType == 5)) return device;
    }
    throw std::runtime_error("no matching thermal device found; use --serial if necessary");
}

LONG login(const USB_DEVICE_INFO& device) {
    USB_USER_LOGIN_INFO info{};
    info.dwSize = sizeof(info);
    info.dwTimeout = 5000;
    info.dwDevIndex = device.dwIndex;
    info.dwVID = device.dwVID;
    info.dwPID = device.dwPID;
    std::memcpy(info.szSerialNumber, device.szSerialNumber, sizeof(info.szSerialNumber));
    std::memcpy(info.szUserName, "admin", 5);
    std::memcpy(info.szPassword, "12345", 5);
    info.byLoginMode = 1;
    USB_DEVICE_REG_RES result{};
    result.dwSize = sizeof(result);
    const LONG user = USB_Login(&info, &result);
    if (user < 0) check_sdk(false, "USB_Login");
    return user;
}

void configure_stream8(LONG user) {
    USB_COMMON_COND cond{};
    cond.byChannelID = 1;
    USB_THERMAL_STREAM_PARAM thermal{};
    thermal.dwSize = sizeof(thermal);
    thermal.byVideoCodingType = 8;
    thermal.dwWidth = kWidth;
    thermal.dwHeight = kHeight;
    thermal.dwFrameRate = 30;
    USB_CONFIG_INPUT_INFO in{};
    USB_CONFIG_OUTPUT_INFO out{};
    in.lpCondBuffer = &cond;
    in.dwCondBufferSize = sizeof(cond);
    in.lpInBuffer = &thermal;
    in.dwInBufferSize = sizeof(thermal);
    check_sdk(USB_SetDeviceConfig(user, USB_SET_THERMAL_STREAM_PARAM, &in, &out),
              "USB_SET_THERMAL_STREAM_PARAM(stream 8)");

    std::this_thread::sleep_for(std::chrono::milliseconds(300));
    USB_VIDEO_PARAM video{};
    video.dwVideoFormat = USB_STREAM_YUY2;
    video.dwWidth = 80;
    video.dwHeight = 8221;
    video.dwFramerate = 30;
    in = {};
    out = {};
    in.lpInBuffer = &video;
    in.dwInBufferSize = sizeof(video);
    check_sdk(USB_SetDeviceConfig(user, USB_SET_VIDEO_PARAM, &in, &out),
              "USB_SET_VIDEO_PARAM(80x8221 YUY2)");

    USB_SRC_STREAM_CFG source{};
    source.dwStreamType = USB_STREAM_YUY2;
    in = {};
    out = {};
    in.lpInBuffer = &source;
    in.dwInBufferSize = sizeof(source);
    if (!USB_SetDeviceConfig(user, USB_SET_SRC_STREAM_TYPE, &in, &out)) {
        const auto code = USB_GetLastError();
        if (code == 21) {
            std::cerr << "warning: USB_SET_SRC_STREAM_TYPE is unavailable; continuing\n";
        } else {
            check_sdk(false, "USB_SET_SRC_STREAM_TYPE(YUY2)");
        }
    }
}

struct LatestFrame {
    std::mutex mutex;
    std::condition_variable changed;
    std::vector<std::uint8_t> bytes;
    std::int32_t source_frame = -1;
    std::uint64_t generation = 0;
    std::atomic<std::uint64_t> invalid{0};
};

void CALLBACK stream_callback(LONG, USB_FRAME_INFO* info, void* user) {
    auto* latest = static_cast<LatestFrame*>(user);
    if (!latest || !info || !info->pBuf) return;
    if (info->dwBufSize != kExpectedBytes || read_le32(info->pBuf) != kVendorMagic) {
        ++latest->invalid;
        return;
    }
    {
        std::lock_guard<std::mutex> lock(latest->mutex);
        latest->bytes.assign(info->pBuf, info->pBuf + info->dwBufSize);
        latest->source_frame = static_cast<std::int32_t>(info->nFrameNum);
        ++latest->generation;
    }
    latest->changed.notify_one();
}

std::uint8_t clamp_byte(int value) {
    return static_cast<std::uint8_t>(std::clamp(value, 0, 255));
}

void yuyv_to_rgb(const std::uint8_t* source, std::vector<std::uint8_t>& rgb) {
    rgb.resize(kWidth * kHeight * 3U);
    for (std::size_t i = 0, out = 0; i < kPlaneBytes; i += 4) {
        const int y0 = static_cast<int>(source[i]);
        const int u = static_cast<int>(source[i + 1]) - 128;
        const int y1 = static_cast<int>(source[i + 2]);
        const int v = static_cast<int>(source[i + 3]) - 128;
        const auto pixel = [&](int y) {
            const int c = std::max(0, y - 16);
            rgb[out++] = clamp_byte((298 * c + 409 * v + 128) >> 8);
            rgb[out++] = clamp_byte((298 * c - 100 * u - 208 * v + 128) >> 8);
            rgb[out++] = clamp_byte((298 * c + 516 * u + 128) >> 8);
        };
        pixel(y0);
        pixel(y1);
    }
}

std::int16_t raw_to_deci(std::uint16_t raw) {
    return static_cast<std::int16_t>(std::lround((static_cast<double>(raw) / 64.0 - 50.0) * 10.0));
}

void temperature_summary(const std::uint8_t* mt, std::int16_t& minimum,
                         std::int16_t& maximum, std::int16_t& center) {
    std::uint16_t min_raw = UINT16_MAX;
    std::uint16_t max_raw = 0;
    for (std::size_t i = 0; i < kWidth * kHeight; ++i) {
        const std::uint16_t raw = static_cast<std::uint16_t>(mt[i * 2]) |
                                  (static_cast<std::uint16_t>(mt[i * 2 + 1]) << 8U);
        min_raw = std::min(min_raw, raw);
        max_raw = std::max(max_raw, raw);
    }
    const std::size_t center_index = (kHeight / 2U) * kWidth + kWidth / 2U;
    const std::uint16_t center_raw = static_cast<std::uint16_t>(mt[center_index * 2]) |
                                     (static_cast<std::uint16_t>(mt[center_index * 2 + 1]) << 8U);
    minimum = raw_to_deci(min_raw);
    maximum = raw_to_deci(max_raw);
    center = raw_to_deci(center_raw);
}

bool write_all(int fd, const void* data, std::size_t size) {
    const auto* p = static_cast<const std::uint8_t*>(data);
    while (size > 0) {
        const ssize_t written = ::write(fd, p, size);
        if (written > 0) {
            p += written;
            size -= static_cast<std::size_t>(written);
        } else if (written < 0 && errno == EINTR) {
            continue;
        } else {
            return false;
        }
    }
    return true;
}

class SdkGuard {
public:
    SdkGuard() { check_sdk(USB_Init(), "USB_Init"); }
    ~SdkGuard() { USB_Cleanup(); }
};

class LoginGuard {
public:
    explicit LoginGuard(LONG user) : user_(user) {}
    ~LoginGuard() { if (user_ >= 0) USB_Logout(user_); }
private:
    LONG user_;
};

}  // namespace

int main(int argc, char** argv) {
    try {
        const Options options = parse_options(argc, argv);
        std::signal(SIGINT, signal_handler);
        std::signal(SIGTERM, signal_handler);
        std::signal(SIGPIPE, signal_handler);
        configure_sdk_load_paths(options.sdk_lib_dir);
        SdkGuard sdk;
        const USB_DEVICE_INFO device = select_device(options);
        const LONG user = login(device);
        LoginGuard login_guard(user);
        configure_stream8(user);

        LatestFrame latest;
        USB_STREAM_CALLBACK_PARAM callback{};
        callback.dwSize = sizeof(callback);
        callback.dwStreamType = USB_STREAM_YUY2;
        callback.funcStreamCallBack = stream_callback;
        callback.pUser = &latest;
        const LONG channel = USB_StartStreamCallback(user, &callback);
        if (channel < 0) check_sdk(false, "USB_StartStreamCallback");
        std::cerr << "live stream started; waiting for TM56 frames\n";

        const auto interval = std::chrono::duration<double>(1.0 / options.display_fps);
        std::uint64_t seen = 0;
        std::vector<std::uint8_t> frame;
        std::vector<std::uint8_t> rgb;
        std::int32_t source_frame = -1;
        std::uint64_t emitted = 0;
        auto next_output = Clock::now();
        while (!g_stop.load()) {
            {
                std::unique_lock<std::mutex> lock(latest.mutex);
                latest.changed.wait_for(lock, std::chrono::milliseconds(250), [&] {
                    return latest.generation != seen || g_stop.load();
                });
                if (g_stop.load()) break;
                if (latest.generation == seen) continue;
                seen = latest.generation;
                frame = latest.bytes;
                source_frame = latest.source_frame;
            }
            const auto now = Clock::now();
            if (now < next_output) continue;
            next_output = now + std::chrono::duration_cast<Clock::duration>(interval);

            std::int16_t minimum = 0, maximum = 0, center = 0;
            const auto* mt = frame.data() + kHeaderBytes;
            const auto* yuyv = mt + kPlaneBytes;
            temperature_summary(mt, minimum, maximum, center);
            yuyv_to_rgb(yuyv, rgb);

            std::uint8_t header[kWireHeaderBytes]{};
            std::memcpy(header, "TM56", 4);
            put_le16(header + 4, 1);
            put_le16(header + 6, kWireHeaderBytes);
            put_le32(header + 8, kWidth);
            put_le32(header + 12, kHeight);
            put_le32(header + 16, static_cast<std::uint32_t>(source_frame));
            put_le16(header + 20, static_cast<std::uint16_t>(minimum));
            put_le16(header + 22, static_cast<std::uint16_t>(maximum));
            put_le16(header + 24, static_cast<std::uint16_t>(center));
            put_le32(header + 28, static_cast<std::uint32_t>(rgb.size()));
            if (!write_all(options.output_fd, header, sizeof(header)) ||
                !write_all(options.output_fd, rgb.data(), rgb.size())) break;
            ++emitted;
        }

        if (!USB_StopChannel(user, static_cast<DWORD>(channel))) {
            check_sdk(false, "USB_StopChannel");
        }
        std::cerr << "live stream stopped; received frames=" << latest.generation
                  << " emitted frames=" << emitted
                  << " invalid frames=" << latest.invalid.load() << '\n';
        return 0;
    } catch (const std::exception& error) {
        std::cerr << "ERROR: " << error.what() << '\n';
        return 1;
    }
}
