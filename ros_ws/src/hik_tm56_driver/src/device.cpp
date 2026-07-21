#include "hik_tm56_driver/device.hpp"

#include "HCUsbSDK.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <sstream>
#include <stdexcept>
#include <thread>

namespace hik_tm56_driver {
namespace {

std::string safeString(const char* data, std::size_t capacity) {
  return std::string(data, std::find(data, data + capacity, '\0'));
}

std::string safeBytes(const BYTE* data, std::size_t capacity) {
  const auto* begin = reinterpret_cast<const char*>(data);
  return std::string(begin, std::find(begin, begin + capacity, '\0'));
}

DeviceDescriptor describe(const USB_DEVICE_INFO& device) {
  DeviceDescriptor result;
  result.manufacturer = safeString(device.szManufacturer, sizeof(device.szManufacturer));
  result.name = safeString(device.szDeviceName, sizeof(device.szDeviceName));
  result.serial = safeString(device.szSerialNumber, sizeof(device.szSerialNumber));
  result.vid = device.dwVID;
  result.pid = device.dwPID;
  result.protocol = device.byProtocolType;
  return result;
}

std::vector<USB_DEVICE_INFO> enumerateNative() {
  const LONG count = USB_GetDeviceCount();
  if (count < 0) throwLastSdkError("USB_GetDeviceCount");
  if (count == 0) return {};
  std::vector<USB_DEVICE_INFO> devices(static_cast<std::size_t>(count));
  for (auto& device : devices) device.dwSize = sizeof(device);
  checkSdk(USB_EnumDevices(static_cast<DWORD>(devices.size()), devices.data()),
           "USB_EnumDevices");
  return devices;
}

int shiftBits(BYTE shift_length) {
  switch (shift_length) {
    case 1: return 6;
    case 2: return 9;
    case 3: return 13;
    case 4: return 16;
    case 5: return 19;
    default: return 0;
  }
}

double decodeFixed(DWORD raw, BYTE mode, BYTE shift_length, bool signed_value) {
  if (mode != 2) return static_cast<double>(raw);
  const int bits = shiftBits(shift_length);
  const double scale = std::ldexp(1.0, bits);
  if (signed_value) return static_cast<double>(static_cast<std::int32_t>(raw)) / scale;
  return static_cast<double>(raw) / scale;
}

DWORD encodeFixed(double value, BYTE mode, BYTE shift_length) {
  if (mode != 2) return static_cast<DWORD>(std::llround(value));
  return static_cast<DWORD>(static_cast<std::int32_t>(
      std::llround(value * std::ldexp(1.0, shiftBits(shift_length)))));
}

ThermometryConfig decodeThermometry(const USB_THERMOMETRY_BASIC_PARAM& raw) {
  ThermometryConfig result;
  result.temperature_range = raw.byTemperatureRange;
  if (raw.byFloatTransMode == 2) {
    result.emissivity = decodeFixed(raw.dwEmissivity, raw.byFloatTransMode,
                                    raw.byShiftLength, false);
    result.distance_m = decodeFixed(raw.dwDistance, raw.byFloatTransMode,
                                    raw.byShiftLength, false);
    result.environment_temperature_c =
        decodeFixed(raw.dwEnviromentTemperature, raw.byFloatTransMode,
                    raw.byShiftLength, true);
    result.reflective_temperature_c =
        decodeFixed(raw.dwReflectiveTemperature, raw.byFloatTransMode,
                    raw.byShiftLength, true);
  } else {
    result.emissivity = raw.dwEmissivity / 100.0;
    result.distance_m = raw.dwDistance / 100.0;
    result.environment_temperature_c = raw.dwEnviromentTemperature / 100.0 - 100.0;
    result.reflective_temperature_c = raw.dwReflectiveTemperature / 10.0 - 100.0;
  }
  result.environment_enabled = raw.byEnviromentTemperatureEnable == 2;
  result.reflective_enabled = raw.byReflectiveEnable == 1;
  return result;
}

void encodeThermometry(const ThermometryConfig& requested,
                       USB_THERMOMETRY_BASIC_PARAM& raw) {
  raw.dwSize = sizeof(raw);
  raw.byTemperatureRangeAutoChangedEnabled = 0;
  raw.byEnabled = 1;
  raw.byTemperatureUnit = 1;
  raw.byTemperatureRange = static_cast<BYTE>(requested.temperature_range);
  raw.byDistanceUnit = 2;
  raw.byEnviromentTemperatureEnable = requested.environment_enabled ? 2 : 1;
  raw.byReflectiveEnable = requested.reflective_enabled ? 1 : 0;

  if (raw.byFloatTransMode == 2) {
    raw.dwEmissivity = encodeFixed(requested.emissivity, raw.byFloatTransMode,
                                   raw.byShiftLength);
    raw.dwDistance = encodeFixed(requested.distance_m, raw.byFloatTransMode,
                                 raw.byShiftLength);
    raw.dwEnviromentTemperature =
        encodeFixed(requested.environment_temperature_c, raw.byFloatTransMode,
                    raw.byShiftLength);
    raw.dwReflectiveTemperature =
        encodeFixed(requested.reflective_temperature_c, raw.byFloatTransMode,
                    raw.byShiftLength);
  } else {
    raw.dwEmissivity = static_cast<DWORD>(std::llround(requested.emissivity * 100.0));
    raw.dwDistance = static_cast<DWORD>(std::llround(requested.distance_m * 100.0));
    raw.dwEnviromentTemperature = static_cast<DWORD>(
        std::llround((requested.environment_temperature_c + 100.0) * 100.0));
    raw.dwReflectiveTemperature = static_cast<DWORD>(
        std::llround((requested.reflective_temperature_c + 100.0) * 10.0));
  }
}

USB_THERMOMETRY_BASIC_PARAM requestThermometry(LONG user_id) {
  USB_COMMON_COND condition{};
  condition.dwSize = sizeof(condition);
  condition.byChannelID = 1;
  USB_THERMOMETRY_BASIC_PARAM raw{};
  raw.dwSize = sizeof(raw);
  USB_CONFIG_INPUT_INFO input{};
  USB_CONFIG_OUTPUT_INFO output{};
  input.lpCondBuffer = &condition;
  input.dwCondBufferSize = sizeof(condition);
  output.lpOutBuffer = &raw;
  output.dwOutBufferSize = sizeof(raw);
  checkSdk(USB_GetDeviceConfig(user_id, USB_GET_THERMOMETRY_BASIC_PARAM, &input, &output),
           "USB_GET_THERMOMETRY_BASIC_PARAM");
  return raw;
}

void validate(const ThermometryConfig& config) {
  if (config.temperature_range != 2 && config.temperature_range != 3) {
    throw std::invalid_argument("temperature_range must be 2 (low) or 3 (high)");
  }
  if (!std::isfinite(config.emissivity) || config.emissivity < 0.01 ||
      config.emissivity > 1.0) {
    throw std::invalid_argument("emissivity must be in [0.01, 1.0]");
  }
  if (!std::isfinite(config.distance_m) || config.distance_m < 0.3 ||
      config.distance_m > 2.0) {
    throw std::invalid_argument("distance_m must be in [0.3, 2.0]");
  }
  const auto valid_temperature = [](double value) {
    return std::isfinite(value) && value >= -100.0 && value <= 1000.0;
  };
  if (!valid_temperature(config.environment_temperature_c)) {
    throw std::invalid_argument("environment_temperature_c must be in [-100, 1000]");
  }
  if (!valid_temperature(config.reflective_temperature_c)) {
    throw std::invalid_argument("reflective_temperature_c must be in [-100, 1000]");
  }
}

}  // namespace

std::vector<DeviceDescriptor> HikDevice::enumerate() {
  std::vector<DeviceDescriptor> result;
  for (const auto& device : enumerateNative()) result.push_back(describe(device));
  return result;
}

HikDevice::HikDevice(SdkRuntime& runtime, const std::string& requested_serial)
    : runtime_(runtime) {
  const auto devices = enumerateNative();
  const USB_DEVICE_INFO* selected = nullptr;
  for (const auto& device : devices) {
    const auto candidate = describe(device);
    const bool serial_matches = requested_serial.empty() || candidate.serial == requested_serial;
    const bool thermal_protocol = candidate.protocol == 3 || candidate.protocol == 5;
    if (serial_matches && thermal_protocol) {
      selected = &device;
      descriptor_ = candidate;
      break;
    }
  }
  if (!selected) {
    std::ostringstream message;
    message << "no matching Hikvision thermal device found";
    if (!requested_serial.empty()) message << " for serial " << requested_serial;
    throw std::runtime_error(message.str());
  }

  USB_USER_LOGIN_INFO login{};
  login.dwSize = sizeof(login);
  login.dwTimeout = 5000;
  login.dwDevIndex = selected->dwIndex;
  login.dwVID = selected->dwVID;
  login.dwPID = selected->dwPID;
  std::memcpy(login.szSerialNumber, selected->szSerialNumber,
              sizeof(login.szSerialNumber));
  std::memcpy(login.szUserName, "admin", 5);
  std::memcpy(login.szPassword, "12345", 5);
  login.byLoginMode = 1;

  USB_DEVICE_REG_RES registration{};
  registration.dwSize = sizeof(registration);
  user_id_ = USB_Login(&login, &registration);
  if (user_id_ < 0) throwLastSdkError("USB_Login");

  registration_.name = safeString(registration.szDeviceName,
                                  sizeof(registration.szDeviceName));
  registration_.serial = safeString(registration.szSerialNumber,
                                    sizeof(registration.szSerialNumber));
  registration_.software_version = registration.dwSoftwareVersion;
}

HikDevice::~HikDevice() {
  if (user_id_ >= 0) {
    USB_Logout(user_id_);
    user_id_ = -1;
  }
}

CommandResult HikDevice::waitForCommand(std::chrono::milliseconds timeout) {
  CommandResult result;
  result.accepted = true;
  const auto deadline = std::chrono::steady_clock::now() + timeout;
  while (std::chrono::steady_clock::now() < deadline) {
    USB_COMMAND_STATE state{};
    state.dwSize = sizeof(state);
    if (!USB_GetCommandState(user_id_, &state)) {
      const DWORD code = USB_GetLastError();
      const char* detail = USB_GetErrorMsg(code);
      result.message = "USB_GetCommandState failed: " + std::to_string(code) + " " +
                       (detail ? detail : "");
      return result;
    }
    result.device_state = state.byState;
    if (state.byState == 0) {
      result.completed = true;
      result.message = "command completed";
      return result;
    }
    if (state.byState != 1) {
      result.message = "device rejected command with state " +
                       std::to_string(state.byState);
      return result;
    }
    std::this_thread::sleep_for(std::chrono::milliseconds(10));
  }
  result.message = "timed out waiting for device command completion";
  return result;
}

ThermometryConfig HikDevice::readThermometry(std::chrono::milliseconds timeout) {
  std::lock_guard<std::mutex> lock(command_mutex_);
  auto raw = requestThermometry(user_id_);
  const auto completion = waitForCommand(timeout);
  if (!completion.completed) throw std::runtime_error(completion.message);
  return decodeThermometry(raw);
}

DeviceSystemInfo HikDevice::readSystemInfo(std::chrono::milliseconds timeout) {
  std::lock_guard<std::mutex> lock(command_mutex_);
  USB_SYSTEM_DEVICE_INFO raw{};
  raw.dwSize = sizeof(raw);
  USB_CONFIG_INPUT_INFO input{};
  USB_CONFIG_OUTPUT_INFO output{};
  output.lpOutBuffer = &raw;
  output.dwOutBufferSize = sizeof(raw);
  checkSdk(USB_GetDeviceConfig(user_id_, USB_GET_SYSTEM_DEVICE_INFO, &input, &output),
           "USB_GET_SYSTEM_DEVICE_INFO");
  const auto completion = waitForCommand(timeout);
  if (!completion.completed) throw std::runtime_error(completion.message);

  DeviceSystemInfo result;
  result.firmware_version = safeBytes(raw.byFirmwareVersion, sizeof(raw.byFirmwareVersion));
  result.encoder_version = safeBytes(raw.byEncoderVersion, sizeof(raw.byEncoderVersion));
  result.hardware_version = safeBytes(raw.byHardwareVersion, sizeof(raw.byHardwareVersion));
  result.second_hardware_version =
      safeBytes(raw.bySecondHardwareVersion, sizeof(raw.bySecondHardwareVersion));
  result.device_type = safeBytes(raw.byDeviceType, sizeof(raw.byDeviceType));
  result.protocol_version = safeBytes(raw.byProtocolVersion, sizeof(raw.byProtocolVersion));
  result.serial = safeBytes(raw.bySerialNumber, sizeof(raw.bySerialNumber));
  result.module_id = safeBytes(raw.byModuleID, sizeof(raw.byModuleID));
  result.device_id = safeBytes(raw.byDeviceID, sizeof(raw.byDeviceID));
  return result;
}

CommandResult HikDevice::setThermometry(const ThermometryConfig& requested,
                                        std::chrono::milliseconds timeout) {
  validate(requested);
  std::lock_guard<std::mutex> lock(command_mutex_);
  auto raw = requestThermometry(user_id_);
  auto read_completion = waitForCommand(timeout);
  if (!read_completion.completed) {
    read_completion.accepted = false;
    read_completion.message = "cannot read current settings before update: " +
                              read_completion.message;
    return read_completion;
  }
  encodeThermometry(requested, raw);

  USB_COMMON_COND condition{};
  condition.dwSize = sizeof(condition);
  condition.byChannelID = 1;
  USB_CONFIG_INPUT_INFO input{};
  USB_CONFIG_OUTPUT_INFO output{};
  input.lpCondBuffer = &condition;
  input.dwCondBufferSize = sizeof(condition);
  input.lpInBuffer = &raw;
  input.dwInBufferSize = sizeof(raw);
  if (!USB_SetDeviceConfig(user_id_, USB_SET_THERMOMETRY_BASIC_PARAM, &input, &output)) {
    const DWORD code = USB_GetLastError();
    const char* detail = USB_GetErrorMsg(code);
    return {false, false, 0xff,
            "USB_SET_THERMOMETRY_BASIC_PARAM failed: " + std::to_string(code) +
                " " + (detail ? detail : "")};
  }
  return waitForCommand(timeout);
}

CommandResult HikDevice::triggerNuc(std::chrono::milliseconds timeout) {
  std::lock_guard<std::mutex> lock(command_mutex_);
  USB_COMMON_COND condition{};
  condition.dwSize = sizeof(condition);
  condition.byChannelID = 1;
  USB_CONTROL_INPUT_INFO input{};
  input.lpCondBuffer = &condition;
  input.dwCondBufferSize = sizeof(condition);
  if (!USB_Control(user_id_, USB_SET_IMAGE_MANUAL_CORRECT, &input)) {
    const DWORD code = USB_GetLastError();
    const char* detail = USB_GetErrorMsg(code);
    return {false, false, 0xff,
            "USB_SET_IMAGE_MANUAL_CORRECT failed: " + std::to_string(code) + " " +
                (detail ? detail : "")};
  }
  return waitForCommand(timeout);
}

void HikDevice::configureTm56Stream8(std::chrono::milliseconds timeout) {
  std::lock_guard<std::mutex> lock(command_mutex_);
  USB_COMMON_COND condition{};
  condition.dwSize = sizeof(condition);
  condition.byChannelID = 1;
  USB_THERMAL_STREAM_PARAM thermal{};
  thermal.dwSize = sizeof(thermal);
  thermal.byVideoCodingType = 8;
  thermal.dwWidth = kSensorWidth;
  thermal.dwHeight = kSensorHeight;
  thermal.dwFrameRate = 30;
  USB_CONFIG_INPUT_INFO input{};
  USB_CONFIG_OUTPUT_INFO output{};
  input.lpCondBuffer = &condition;
  input.dwCondBufferSize = sizeof(condition);
  input.lpInBuffer = &thermal;
  input.dwInBufferSize = sizeof(thermal);
  checkSdk(USB_SetDeviceConfig(user_id_, USB_SET_THERMAL_STREAM_PARAM, &input, &output),
           "USB_SET_THERMAL_STREAM_PARAM(stream 8)");
  const auto completion = waitForCommand(timeout);
  if (!completion.completed) throw std::runtime_error(completion.message);

  std::this_thread::sleep_for(std::chrono::milliseconds(300));
  USB_VIDEO_PARAM video{};
  video.dwVideoFormat = USB_STREAM_YUY2;
  video.dwWidth = 80;
  video.dwHeight = 8221;
  video.dwFramerate = 30;
  input = {};
  output = {};
  input.lpInBuffer = &video;
  input.dwInBufferSize = sizeof(video);
  checkSdk(USB_SetDeviceConfig(user_id_, USB_SET_VIDEO_PARAM, &input, &output),
           "USB_SET_VIDEO_PARAM(80x8221 YUY2)");

  USB_SRC_STREAM_CFG source{};
  source.dwStreamType = USB_STREAM_YUY2;
  source.bUseAudio = 0;
  input = {};
  output = {};
  input.lpInBuffer = &source;
  input.dwInBufferSize = sizeof(source);
  if (!USB_SetDeviceConfig(user_id_, USB_SET_SRC_STREAM_TYPE, &input, &output)) {
    const DWORD code = USB_GetLastError();
    if (code != 21) throwLastSdkError("USB_SET_SRC_STREAM_TYPE(YUY2)");
  }
}

}  // namespace hik_tm56_driver
