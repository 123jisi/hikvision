#include "HCUsbSDK.h"
#include "tseq_writer.h"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <condition_variable>
#include <csignal>
#include <cstdint>
#include <cstring>
#include <deque>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <mutex>
#include <sstream>
#include <stdexcept>
#include <string>
#include <thread>
#include <vector>

namespace fs = std::filesystem;
using Clock = std::chrono::steady_clock;

namespace {

constexpr std::uint32_t kSensorWidth = 640;
constexpr std::uint32_t kSensorHeight = 512;
constexpr std::size_t kThermalHeaderBytes = 4640;
constexpr std::size_t kTemperatureBytes = kSensorWidth * kSensorHeight * 2U;
constexpr std::size_t kYuvBytes = kSensorWidth * kSensorHeight * 2U;
constexpr std::size_t kExpectedFrameBytes = kThermalHeaderBytes + kTemperatureBytes + kYuvBytes;
constexpr std::uint32_t kVendorMagic = 0x70827773U;

std::atomic<bool> g_stop{false};

std::uint64_t unix_ns() {
    return static_cast<std::uint64_t>(std::chrono::duration_cast<std::chrono::nanoseconds>(
        std::chrono::system_clock::now().time_since_epoch()).count());
}

std::uint64_t monotonic_ns() {
    return static_cast<std::uint64_t>(std::chrono::duration_cast<std::chrono::nanoseconds>(
        Clock::now().time_since_epoch()).count());
}

void signal_handler(int) {
    g_stop.store(true);
}

std::uint32_t read_le32(const std::uint8_t* p) {
    return static_cast<std::uint32_t>(p[0]) |
           (static_cast<std::uint32_t>(p[1]) << 8U) |
           (static_cast<std::uint32_t>(p[2]) << 16U) |
           (static_cast<std::uint32_t>(p[3]) << 24U);
}

std::string json_escape(const std::string& value) {
    std::ostringstream out;
    for (const unsigned char c : value) {
        switch (c) {
            case '\\': out << "\\\\"; break;
            case '"': out << "\\\""; break;
            case '\n': out << "\\n"; break;
            case '\r': out << "\\r"; break;
            case '\t': out << "\\t"; break;
            default:
                if (c < 0x20) {
                    out << "\\u" << std::hex << std::setw(4) << std::setfill('0')
                        << static_cast<int>(c) << std::dec;
                } else {
                    out << c;
                }
        }
    }
    return out.str();
}

std::string sdk_version_string() {
    const auto v = USB_GetSDKVersion();
    std::ostringstream out;
    out << ((v >> 24U) & 0xffU) << '.' << ((v >> 16U) & 0xffU) << '.'
        << ((v >> 8U) & 0xffU) << '.' << (v & 0xffU);
    return out.str();
}

struct Options {
    fs::path output;
    fs::path sdk_lib_dir;
    std::string serial;
    double duration_seconds = 0.0;
    std::size_t queue_capacity = 16;
    bool save_vendor_stream = false;
    bool save_yuv = true;
    bool apply_thermometry = false;
    int temperature_range = 2;
    double emissivity = 0.97;
    double distance_m = 1.0;
    bool environment_enabled = false;
    double environment_c = 20.0;
};

void usage(const char* argv0) {
    std::cout
        << "Usage: " << argv0 << " --output SESSION_DIR [options]\n"
        << "  --serial SERIAL          select a device by serial number\n"
        << "  --sdk-lib-dir DIR        HCUSBSDK dependency directory (normally auto-detected)\n"
        << "  --duration SECONDS       stop automatically; 0 means Ctrl-C\n"
        << "  --queue N                callback queue capacity (default 16)\n"
        << "  --save-vendor-stream     save length-prefixed complete Hikvision frames\n"
        << "  --no-yuv                 do not save concatenated YUYV preview frames\n"
        << "  --apply-thermometry      explicitly write the following device settings\n"
        << "  --range low|high         low=-20..150 C, high=100..550 C\n"
        << "  --emissivity VALUE       0.01..1.00\n"
        << "  --distance-m VALUE       0.3..2.0 m\n"
        << "  --environment-c VALUE    enable and set ambient temperature\n";
}

Options parse_options(int argc, char** argv) {
    Options o;
    for (int i = 1; i < argc; ++i) {
        const std::string arg = argv[i];
        auto value = [&](const char* name) -> std::string {
            if (++i >= argc) throw std::runtime_error(std::string("missing value for ") + name);
            return argv[i];
        };
        if (arg == "--output") o.output = value("--output");
        else if (arg == "--serial") o.serial = value("--serial");
        else if (arg == "--sdk-lib-dir") o.sdk_lib_dir = value("--sdk-lib-dir");
        else if (arg == "--duration") o.duration_seconds = std::stod(value("--duration"));
        else if (arg == "--queue") o.queue_capacity = std::stoul(value("--queue"));
        else if (arg == "--save-vendor-stream") o.save_vendor_stream = true;
        else if (arg == "--no-yuv") o.save_yuv = false;
        else if (arg == "--apply-thermometry") o.apply_thermometry = true;
        else if (arg == "--range") {
            const auto v = value("--range");
            if (v == "low") o.temperature_range = 2;
            else if (v == "high") o.temperature_range = 3;
            else throw std::runtime_error("--range must be low or high");
        } else if (arg == "--emissivity") o.emissivity = std::stod(value("--emissivity"));
        else if (arg == "--distance-m") o.distance_m = std::stod(value("--distance-m"));
        else if (arg == "--environment-c") {
            o.environment_enabled = true;
            o.environment_c = std::stod(value("--environment-c"));
        } else if (arg == "--help" || arg == "-h") {
            usage(argv[0]);
            std::exit(0);
        } else {
            throw std::runtime_error("unknown argument: " + arg);
        }
    }
    if (o.output.empty()) throw std::runtime_error("--output is required");
    if (o.duration_seconds < 0.0) throw std::runtime_error("duration cannot be negative");
    if (o.queue_capacity == 0) throw std::runtime_error("queue capacity must be positive");
    if (o.emissivity < 0.01 || o.emissivity > 1.0) throw std::runtime_error("emissivity out of range");
    if (o.distance_m < 0.3 || o.distance_m > 2.0) throw std::runtime_error("distance out of range");
    return o;
}

fs::path default_sdk_lib_dir() {
    std::error_code error;
    const fs::path executable = fs::read_symlink("/proc/self/exe", error);
    if (error) throw std::runtime_error("cannot resolve /proc/self/exe: " + error.message());
    return fs::weakly_canonical(executable.parent_path() / "../../sdk" /
                                HIK_TM56_SDK_ARCH / "lib");
}

void configure_sdk_load_paths(const fs::path& requested_dir) {
    const fs::path directory = requested_dir.empty()
        ? default_sdk_lib_dir() : fs::absolute(requested_dir);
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
            throw std::runtime_error("HCUSBSDK dependency path is too long: " + value);
        }
        USB_LOCAL_LOAD_PATH config{};
        config.emType = item.type;
        std::memcpy(config.byLoadPath, value.c_str(), value.size() + 1);
        if (!USB_SetSDKLocalCfg(ENUM_LOCAL_CFG_TYPE_LOAD_PATH, &config)) {
            throw std::runtime_error("USB_SetSDKLocalCfg failed for " + value);
        }
    }
    std::cout << "HCUSBSDK dependency directory: " << directory << '\n';
}

struct Packet {
    std::vector<std::uint8_t> bytes;
    std::uint64_t host_mono_ns = 0;
    std::uint64_t host_unix_ns = 0;
    std::int64_t source_frame_number = -1;
    std::int64_t source_stamp = -1;
};

class PacketQueue {
public:
    explicit PacketQueue(std::size_t capacity) : capacity_(capacity) {}

    bool push(Packet&& packet) {
        std::lock_guard<std::mutex> lock(mutex_);
        if (closed_ || queue_.size() >= capacity_) return false;
        queue_.push_back(std::move(packet));
        cv_.notify_one();
        return true;
    }

    bool pop(Packet& packet) {
        std::unique_lock<std::mutex> lock(mutex_);
        cv_.wait(lock, [&] { return closed_ || !queue_.empty(); });
        if (queue_.empty()) return false;
        packet = std::move(queue_.front());
        queue_.pop_front();
        return true;
    }

    void close() {
        std::lock_guard<std::mutex> lock(mutex_);
        closed_ = true;
        cv_.notify_all();
    }

private:
    const std::size_t capacity_;
    std::mutex mutex_;
    std::condition_variable cv_;
    std::deque<Packet> queue_;
    bool closed_ = false;
};

struct CaptureStats {
    std::atomic<std::uint64_t> callbacks{0};
    std::atomic<std::uint64_t> queue_drops{0};
    std::atomic<std::uint64_t> invalid_sizes{0};
    std::atomic<std::uint64_t> invalid_magic{0};
    std::atomic<std::uint64_t> written{0};
    std::atomic<std::uint64_t> source_gaps{0};
};

class SessionWriter {
public:
    SessionWriter(const Options& options, std::uint64_t created_ns)
        : options_(options),
          sequence_((options.output / "capture/temperature.tseq").string(),
                    kSensorWidth, kSensorHeight, created_ns),
          index_(options.output / "capture/frame_index.csv", std::ios::trunc) {
        if (!index_) throw std::runtime_error("cannot create frame_index.csv");
        index_ << "sequence,host_monotonic_ns,host_unix_ns,source_frame_number,source_stamp,flags\n";
        if (options.save_yuv) {
            yuv_.open(options.output / "capture/vendor_preview.yuyv", std::ios::binary | std::ios::trunc);
            if (!yuv_) throw std::runtime_error("cannot create vendor_preview.yuyv");
        }
        if (options.save_vendor_stream) {
            vendor_.open(options.output / "capture/vendor_stream.bin", std::ios::binary | std::ios::trunc);
            if (!vendor_) throw std::runtime_error("cannot create vendor_stream.bin");
        }
    }

    bool write(const Packet& packet, CaptureStats& stats) {
        if (vendor_) {
            const std::uint32_t n = static_cast<std::uint32_t>(packet.bytes.size());
            const char size_bytes[4] = {static_cast<char>(n & 0xffU), static_cast<char>((n >> 8U) & 0xffU),
                                        static_cast<char>((n >> 16U) & 0xffU), static_cast<char>((n >> 24U) & 0xffU)};
            vendor_.write(size_bytes, 4);
            vendor_.write(reinterpret_cast<const char*>(packet.bytes.data()),
                          static_cast<std::streamsize>(packet.bytes.size()));
        }
        if (packet.bytes.size() != kExpectedFrameBytes) {
            ++stats.invalid_sizes;
            return false;
        }
        const bool magic_ok = read_le32(packet.bytes.data()) == kVendorMagic;
        if (!magic_ok) ++stats.invalid_magic;

        std::vector<std::int16_t> temperatures(kSensorWidth * kSensorHeight);
        const auto* mt = packet.bytes.data() + kThermalHeaderBytes;
        for (std::size_t i = 0; i < temperatures.size(); ++i) {
            const std::uint16_t raw = static_cast<std::uint16_t>(mt[i * 2]) |
                                      (static_cast<std::uint16_t>(mt[i * 2 + 1]) << 8U);
            const double celsius = static_cast<double>(raw) / 64.0 - 50.0;
            const long deci = std::lround(celsius * 10.0);
            temperatures[i] = (deci <= INT16_MIN || deci > INT16_MAX)
                ? tseq::kInvalidTemperature : static_cast<std::int16_t>(deci);
        }

        tseq::FrameMeta meta;
        meta.flags = tseq::kFrameValid | (magic_ok ? tseq::kVendorMagicValid : 0U);
        if (last_source_frame_ >= 0 && packet.source_frame_number > last_source_frame_ + 1) {
            meta.flags |= tseq::kSourceGapBefore;
            stats.source_gaps += static_cast<std::uint64_t>(packet.source_frame_number - last_source_frame_ - 1);
        }
        meta.sequence = next_sequence_++;
        meta.host_monotonic_ns = packet.host_mono_ns;
        meta.host_unix_ns = packet.host_unix_ns;
        meta.source_frame_number = packet.source_frame_number;
        meta.source_stamp = packet.source_stamp;
        sequence_.write_frame(meta, temperatures);
        index_ << meta.sequence << ',' << meta.host_monotonic_ns << ',' << meta.host_unix_ns << ','
               << meta.source_frame_number << ',' << meta.source_stamp << ',' << meta.flags << '\n';

        if (yuv_) {
            const auto* yuv = packet.bytes.data() + kThermalHeaderBytes + kTemperatureBytes;
            yuv_.write(reinterpret_cast<const char*>(yuv), static_cast<std::streamsize>(kYuvBytes));
        }
        last_source_frame_ = packet.source_frame_number;
        ++stats.written;
        return true;
    }

private:
    const Options& options_;
    tseq::Writer sequence_;
    std::ofstream index_;
    std::ofstream yuv_;
    std::ofstream vendor_;
    std::uint64_t next_sequence_ = 0;
    std::int64_t last_source_frame_ = -1;
};

struct CallbackContext {
    PacketQueue* queue = nullptr;
    CaptureStats* stats = nullptr;
};

void CALLBACK stream_callback(LONG, USB_FRAME_INFO* info, void* user) {
    auto* context = static_cast<CallbackContext*>(user);
    if (!context || !info || !info->pBuf || info->dwBufSize == 0) return;
    ++context->stats->callbacks;
    Packet packet;
    packet.host_mono_ns = monotonic_ns();
    packet.host_unix_ns = unix_ns();
    packet.source_frame_number = info->nFrameNum;
    packet.source_stamp = info->nStamp;
    packet.bytes.assign(info->pBuf, info->pBuf + info->dwBufSize);
    if (!context->queue->push(std::move(packet))) ++context->stats->queue_drops;
}

std::string safe_cstr(const char* p, std::size_t n) {
    return std::string(p, std::find(p, p + n, '\0'));
}

void check_sdk(bool ok, const std::string& action) {
    if (!ok) {
        const auto code = USB_GetLastError();
        const char* message = USB_GetErrorMsg(code);
        throw std::runtime_error(action + " failed: " + std::to_string(code) + " " +
                                 (message ? message : ""));
    }
}

USB_DEVICE_INFO select_device(const Options& options) {
    const LONG count = USB_GetDeviceCount();
    if (count <= 0) throw std::runtime_error("no USB SDK devices found");
    std::vector<USB_DEVICE_INFO> devices(static_cast<std::size_t>(count));
    for (auto& d : devices) d.dwSize = sizeof(d);
    check_sdk(USB_EnumDevices(static_cast<DWORD>(count), devices.data()), "USB_EnumDevices");

    std::cout << "Detected devices:\n";
    for (std::size_t i = 0; i < devices.size(); ++i) {
        std::cout << "  [" << i << "] " << safe_cstr(devices[i].szDeviceName, sizeof(devices[i].szDeviceName))
                  << " serial=" << safe_cstr(devices[i].szSerialNumber, sizeof(devices[i].szSerialNumber))
                  << " protocol=" << static_cast<int>(devices[i].byProtocolType) << '\n';
    }

    for (const auto& d : devices) {
        const auto serial = safe_cstr(d.szSerialNumber, sizeof(d.szSerialNumber));
        const bool serial_ok = options.serial.empty() || serial == options.serial;
        const bool thermal = d.byProtocolType == 3 || d.byProtocolType == 5;
        if (serial_ok && thermal) return d;
    }
    throw std::runtime_error("no matching thermal device found; use --serial if necessary");
}

LONG login(const USB_DEVICE_INFO& device, USB_DEVICE_REG_RES& result) {
    USB_USER_LOGIN_INFO login_info{};
    login_info.dwSize = sizeof(login_info);
    login_info.dwTimeout = 5000;
    login_info.dwDevIndex = device.dwIndex;
    login_info.dwVID = device.dwVID;
    login_info.dwPID = device.dwPID;
    std::memcpy(login_info.szSerialNumber, device.szSerialNumber, sizeof(login_info.szSerialNumber));
    std::memcpy(login_info.szUserName, "admin", 5);
    std::memcpy(login_info.szPassword, "12345", 5);
    login_info.byLoginMode = 1;
    result = {};
    result.dwSize = sizeof(result);
    const LONG user = USB_Login(&login_info, &result);
    if (user < 0) check_sdk(false, "USB_Login");
    return user;
}

USB_THERMOMETRY_BASIC_PARAM get_thermometry(LONG user) {
    USB_COMMON_COND cond{};
    cond.byChannelID = 1;
    USB_THERMOMETRY_BASIC_PARAM param{};
    USB_CONFIG_INPUT_INFO in{};
    USB_CONFIG_OUTPUT_INFO out{};
    in.lpCondBuffer = &cond;
    in.dwCondBufferSize = sizeof(cond);
    out.lpOutBuffer = &param;
    out.dwOutBufferSize = sizeof(param);
    check_sdk(USB_GetDeviceConfig(user, USB_GET_THERMOMETRY_BASIC_PARAM, &in, &out),
              "USB_GET_THERMOMETRY_BASIC_PARAM");
    return param;
}

void apply_thermometry(LONG user, const Options& options,
                       USB_THERMOMETRY_BASIC_PARAM& param) {
    param.dwSize = sizeof(param);
    param.byTemperatureRangeAutoChangedEnabled = 0;
    param.byEnabled = 1;
    param.byTemperatureUnit = 1;
    param.byTemperatureRange = static_cast<BYTE>(options.temperature_range);
    param.dwEmissivity = static_cast<DWORD>(std::lround(options.emissivity * 100.0));
    param.byDistanceUnit = 2;
    param.dwDistance = static_cast<DWORD>(std::lround(options.distance_m * 100.0));
    param.byEnviromentTemperatureEnable = options.environment_enabled ? 2 : 1;
    if (options.environment_enabled) {
        param.dwEnviromentTemperature = static_cast<DWORD>(
            std::lround((options.environment_c + 100.0) * 100.0));
    }
    USB_COMMON_COND cond{};
    cond.byChannelID = 1;
    USB_CONFIG_INPUT_INFO in{};
    USB_CONFIG_OUTPUT_INFO out{};
    in.lpCondBuffer = &cond;
    in.dwCondBufferSize = sizeof(cond);
    in.lpInBuffer = &param;
    in.dwInBufferSize = sizeof(param);
    check_sdk(USB_SetDeviceConfig(user, USB_SET_THERMOMETRY_BASIC_PARAM, &in, &out),
              "USB_SET_THERMOMETRY_BASIC_PARAM");
}

void configure_stream8(LONG user) {
    USB_COMMON_COND cond{};
    cond.byChannelID = 1;
    USB_THERMAL_STREAM_PARAM thermal{};
    thermal.dwSize = sizeof(thermal);
    thermal.byVideoCodingType = 8;
    thermal.dwWidth = kSensorWidth;
    thermal.dwHeight = kSensorHeight;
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
    source.bUseAudio = 0;
    in = {};
    out = {};
    in.lpInBuffer = &source;
    in.dwInBufferSize = sizeof(source);
    if (!USB_SetDeviceConfig(user, USB_SET_SRC_STREAM_TYPE, &in, &out)) {
        const auto code = USB_GetLastError();
        const char* message = USB_GetErrorMsg(code);
        // Some Linux HCUSBSDK builds expose this API but return error 21
        // (not implemented). USB_SET_VIDEO_PARAM and the callback stream type
        // are sufficient for UVC stream selection on those builds.
        if (code == 21) {
            std::cerr << "WARNING: USB_SET_SRC_STREAM_TYPE is not implemented by this Linux SDK; "
                      << "continuing with YUY2 video/callback configuration\n";
        } else {
            throw std::runtime_error("USB_SET_SRC_STREAM_TYPE(YUY2) failed: " +
                                     std::to_string(code) + " " + (message ? message : ""));
        }
    }
}

void write_manifest(const Options& options, const USB_DEVICE_INFO& device,
                    const USB_DEVICE_REG_RES& registration,
                    const USB_THERMOMETRY_BASIC_PARAM& thermometry,
                    const CaptureStats& stats, std::uint64_t started_ns,
                    std::uint64_t ended_ns, const std::string& state) {
    std::ofstream out(options.output / "capture/manifest.json", std::ios::trunc);
    if (!out) throw std::runtime_error("cannot write manifest.json");
    const auto serial = safe_cstr(device.szSerialNumber, sizeof(device.szSerialNumber));
    const auto name = safe_cstr(device.szDeviceName, sizeof(device.szDeviceName));
    out << "{\n"
        << "  \"schema\": \"thermal-test-session/v1\",\n"
        << "  \"state\": \"" << state << "\",\n"
        << "  \"capture_started_unix_ns\": " << started_ns << ",\n"
        << "  \"capture_ended_unix_ns\": " << ended_ns << ",\n"
        << "  \"device\": {\"vendor\": \"Hikvision\", \"model\": \""
        << json_escape(name) << "\", \"serial\": \"" << json_escape(serial)
        << "\", \"vid\": " << device.dwVID << ", \"pid\": " << device.dwPID
        << ", \"firmware_version_raw\": " << registration.dwSoftwareVersion << "},\n"
        << "  \"sdk\": {\"name\": \"HCUSBSDK\", \"version\": \""
        << sdk_version_string() << "\"},\n"
        << "  \"stream\": {\"vendor_type\": 8, \"sensor_width\": 640, \"sensor_height\": 512,"
           " \"requested_fps\": 30, \"expected_vendor_frame_bytes\": " << kExpectedFrameBytes << "},\n"
        << "  \"temperature_format\": {\"file\": \"temperature.tseq\", \"encoding\": "
           "\"little-endian int16\", \"unit_celsius\": 0.1, \"invalid_value\": -32768},\n"
        << "  \"preview\": {\"file\": "
        << (options.save_yuv ? "\"vendor_preview.yuyv\"" : "null")
        << ", \"format\": \"YUYV422\", \"width\": 640, \"height\": 512},\n"
        << "  \"thermometry\": {\"settings_written_by_tool\": "
        << (options.apply_thermometry ? "true" : "false")
        << ", \"enabled\": " << static_cast<int>(thermometry.byEnabled)
        << ", \"range_id\": " << static_cast<int>(thermometry.byTemperatureRange)
        << ", \"emissivity_raw\": " << thermometry.dwEmissivity
        << ", \"emissivity\": " << thermometry.dwEmissivity / 100.0
        << ", \"distance_raw\": " << thermometry.dwDistance
        << ", \"distance_m\": " << thermometry.dwDistance / 100.0
        << ", \"environment_enabled_raw\": "
        << static_cast<int>(thermometry.byEnviromentTemperatureEnable)
        << ", \"environment_temperature_raw\": " << thermometry.dwEnviromentTemperature
        << ", \"environment_temperature_c\": "
        << thermometry.dwEnviromentTemperature / 100.0 - 100.0 << "},\n"
        << "  \"statistics\": {\"callbacks\": " << stats.callbacks.load()
        << ", \"frames_written\": " << stats.written.load()
        << ", \"callback_queue_drops\": " << stats.queue_drops.load()
        << ", \"invalid_frame_sizes\": " << stats.invalid_sizes.load()
        << ", \"invalid_vendor_magic\": " << stats.invalid_magic.load()
        << ", \"estimated_source_drops\": " << stats.source_gaps.load() << "}\n"
        << "}\n";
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
        if (fs::exists(options.output / "capture/temperature.tseq") ||
            fs::exists(options.output / "capture/manifest.json")) {
            throw std::runtime_error("output session already contains capture data; choose a new directory");
        }
        std::signal(SIGINT, signal_handler);
        std::signal(SIGTERM, signal_handler);

        configure_sdk_load_paths(options.sdk_lib_dir);
        SdkGuard sdk;
        const auto device = select_device(options);
        USB_DEVICE_REG_RES registration{};
        const LONG user = login(device, registration);
        LoginGuard login_guard(user);
        auto thermometry = get_thermometry(user);
        if (options.apply_thermometry) {
            std::cout << "Applying explicit thermometry settings (device may persist them)...\n";
            apply_thermometry(user, options, thermometry);
            std::this_thread::sleep_for(std::chrono::milliseconds(500));
            thermometry = get_thermometry(user);
        }
        configure_stream8(user);

        fs::create_directories(options.output / "capture");
        fs::create_directories(options.output / "annotations");
        fs::create_directories(options.output / "analysis");

        const std::uint64_t started_ns = unix_ns();
        CaptureStats stats;
        write_manifest(options, device, registration, thermometry, stats,
                       started_ns, 0, "capturing");
        PacketQueue queue(options.queue_capacity);
        SessionWriter writer(options, started_ns);
        CallbackContext context{&queue, &stats};
        std::atomic<bool> worker_failed{false};
        std::string worker_error;
        USB_STREAM_CALLBACK_PARAM callback{};
        callback.dwSize = sizeof(callback);
        callback.dwStreamType = USB_STREAM_YUY2;
        callback.funcStreamCallBack = stream_callback;
        callback.pUser = &context;
        callback.bUseAudio = 0;
        const LONG channel = USB_StartStreamCallback(user, &callback);
        if (channel < 0) check_sdk(false, "USB_StartStreamCallback");
        std::thread worker([&] {
            try {
                Packet packet;
                while (queue.pop(packet)) writer.write(packet, stats);
            } catch (const std::exception& e) {
                worker_error = e.what();
                worker_failed.store(true);
                g_stop.store(true);
            }
        });

        std::cout << "Capturing TM56 stream 8. Press Ctrl-C to stop.\n";
        const auto start = Clock::now();
        auto last = start;
        std::uint64_t last_count = 0;
        while (!g_stop.load()) {
            std::this_thread::sleep_for(std::chrono::milliseconds(100));
            const auto now = Clock::now();
            if (options.duration_seconds > 0.0 &&
                std::chrono::duration<double>(now - start).count() >= options.duration_seconds) break;
            if (now - last >= std::chrono::seconds(1)) {
                const auto count = stats.callbacks.load();
                const double seconds = std::chrono::duration<double>(now - last).count();
                std::cout << "\rframes=" << stats.written.load()
                          << " callback_fps=" << (count - last_count) / seconds
                          << " queue_drops=" << stats.queue_drops.load()
                          << " invalid=" << stats.invalid_sizes.load() << std::flush;
                last = now;
                last_count = count;
            }
        }
        std::cout << "\nStopping capture...\n";
        const bool stopped = USB_StopChannel(user, static_cast<DWORD>(channel));
        queue.close();
        worker.join();
        if (!stopped) check_sdk(false, "USB_StopChannel");
        if (worker_failed.load()) throw std::runtime_error("writer thread failed: " + worker_error);
        const std::uint64_t ended_ns = unix_ns();
        write_manifest(options, device, registration, thermometry, stats,
                       started_ns, ended_ns, "complete");
        std::cout << "Session complete: " << options.output << "\n"
                  << "frames written=" << stats.written.load()
                  << " queue drops=" << stats.queue_drops.load()
                  << " invalid sizes=" << stats.invalid_sizes.load() << '\n';
        return stats.written.load() == 0 ? 2 : 0;
    } catch (const std::exception& e) {
        std::cerr << "ERROR: " << e.what() << '\n';
        usage(argv[0]);
        return 1;
    }
}
