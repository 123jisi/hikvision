#pragma once

#include <chrono>
#include <cstdint>
#include <string>
#include <vector>

namespace hik_tm56_driver {

constexpr std::uint32_t kSensorWidth = 640;
constexpr std::uint32_t kSensorHeight = 512;
constexpr std::size_t kThermalHeaderBytes = 4640;
constexpr std::size_t kTemperatureBytes =
    static_cast<std::size_t>(kSensorWidth) * kSensorHeight * 2U;
constexpr std::size_t kYuyvBytes = kTemperatureBytes;
constexpr std::size_t kExpectedFrameBytes =
    kThermalHeaderBytes + kTemperatureBytes + kYuyvBytes;
constexpr std::uint32_t kVendorMagic = 0x70827773U;

struct DeviceDescriptor {
  std::string manufacturer;
  std::string name;
  std::string serial;
  std::uint32_t vid = 0;
  std::uint32_t pid = 0;
  std::uint8_t protocol = 0;
};

struct DeviceRegistration {
  std::string name;
  std::string serial;
  std::uint32_t software_version = 0;
};

struct DeviceSystemInfo {
  std::string firmware_version;
  std::string encoder_version;
  std::string hardware_version;
  std::string second_hardware_version;
  std::string device_type;
  std::string protocol_version;
  std::string serial;
  std::string module_id;
  std::string device_id;
};

struct ThermometryConfig {
  int temperature_range = 0;
  double emissivity = 0.0;
  double distance_m = 0.0;
  bool environment_enabled = false;
  double environment_temperature_c = 0.0;
  bool reflective_enabled = false;
  double reflective_temperature_c = 0.0;
};

struct CommandResult {
  bool accepted = false;
  bool completed = false;
  std::uint8_t device_state = 0xff;
  std::string message;
};

struct RawPacket {
  std::vector<std::uint8_t> bytes;
  std::chrono::steady_clock::time_point receive_monotonic;
  std::int64_t source_frame_number = -1;
  std::int64_t source_stamp = -1;
};

struct ThermalFrame {
  std::uint32_t width = 0;
  std::uint32_t height = 0;
  std::int64_t source_frame_number = -1;
  std::int64_t source_stamp = -1;
  std::chrono::steady_clock::time_point receive_monotonic;
  std::vector<float> temperature_c;
  std::vector<std::uint8_t> vendor_frame;

  const std::uint8_t* rawTemperatureData() const {
    return vendor_frame.data() + kThermalHeaderBytes;
  }

  const std::uint8_t* yuyvData() const {
    return vendor_frame.data() + kThermalHeaderBytes + kTemperatureBytes;
  }
};

}  // namespace hik_tm56_driver
