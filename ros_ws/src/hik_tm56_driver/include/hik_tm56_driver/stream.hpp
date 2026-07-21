#pragma once

#include "hik_tm56_driver/device.hpp"
#include "hik_tm56_driver/types.hpp"

#include <atomic>
#include <functional>

struct tagUSB_FRAME_INFO;

namespace hik_tm56_driver {

class HikStream {
 public:
  using PacketCallback = std::function<void(RawPacket&&)>;

  HikStream(HikDevice& device, PacketCallback callback);
  ~HikStream();

  HikStream(const HikStream&) = delete;
  HikStream& operator=(const HikStream&) = delete;

  void start();
  void stop();
  bool running() const { return running_.load(); }

 private:
  static void streamCallback(int handle, tagUSB_FRAME_INFO* info, void* user);

  HikDevice& device_;
  PacketCallback callback_;
  int channel_handle_ = -1;
  std::atomic<bool> running_{false};
};

}  // namespace hik_tm56_driver
