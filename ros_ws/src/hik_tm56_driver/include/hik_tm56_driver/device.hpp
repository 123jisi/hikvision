#pragma once

#include "hik_tm56_driver/sdk_runtime.hpp"
#include "hik_tm56_driver/types.hpp"

#include <chrono>
#include <mutex>
#include <string>
#include <vector>

namespace hik_tm56_driver {

class HikDevice {
 public:
  explicit HikDevice(SdkRuntime& runtime, const std::string& requested_serial = {});
  ~HikDevice();

  HikDevice(const HikDevice&) = delete;
  HikDevice& operator=(const HikDevice&) = delete;

  static std::vector<DeviceDescriptor> enumerate();

  const DeviceDescriptor& descriptor() const { return descriptor_; }
  const DeviceRegistration& registration() const { return registration_; }

  DeviceSystemInfo readSystemInfo(
      std::chrono::milliseconds timeout = std::chrono::milliseconds(1500));
  ThermometryConfig readThermometry(
      std::chrono::milliseconds timeout = std::chrono::milliseconds(1500));
  CommandResult setThermometry(
      const ThermometryConfig& requested,
      std::chrono::milliseconds timeout = std::chrono::milliseconds(2000));
  CommandResult triggerNuc(
      std::chrono::milliseconds timeout = std::chrono::milliseconds(3000));
  void configureTm56Stream8(
      std::chrono::milliseconds timeout = std::chrono::milliseconds(2000));

  int nativeHandle() const { return user_id_; }

 private:
  CommandResult waitForCommand(std::chrono::milliseconds timeout);

  SdkRuntime& runtime_;
  int user_id_ = -1;
  DeviceDescriptor descriptor_;
  DeviceRegistration registration_;
  std::mutex command_mutex_;
};

}  // namespace hik_tm56_driver
