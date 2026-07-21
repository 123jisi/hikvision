#include "hik_tm56_driver/stream.hpp"

#include "HCUsbSDK.h"

#include <chrono>
#include <exception>
#include <stdexcept>
#include <utility>

namespace hik_tm56_driver {

HikStream::HikStream(HikDevice& device, PacketCallback callback)
    : device_(device), callback_(std::move(callback)) {
  if (!callback_) throw std::invalid_argument("stream packet callback must be set");
}

HikStream::~HikStream() {
  try {
    stop();
  } catch (...) {
  }
}

void HikStream::start() {
  if (running_.load()) throw std::logic_error("TM56 stream is already running");
  device_.configureTm56Stream8();
  USB_STREAM_CALLBACK_PARAM parameters{};
  parameters.dwSize = sizeof(parameters);
  parameters.dwStreamType = USB_STREAM_YUY2;
  parameters.funcStreamCallBack = &HikStream::streamCallback;
  parameters.pUser = this;
  parameters.bUseAudio = 0;
  running_.store(true);
  channel_handle_ = USB_StartStreamCallback(device_.nativeHandle(), &parameters);
  if (channel_handle_ < 0) {
    running_.store(false);
    throwLastSdkError("USB_StartStreamCallback");
  }
}

void HikStream::stop() {
  if (channel_handle_ < 0) {
    running_.store(false);
    return;
  }
  running_.store(false);
  const int handle = channel_handle_;
  channel_handle_ = -1;
  checkSdk(USB_StopChannel(device_.nativeHandle(), static_cast<DWORD>(handle)),
           "USB_StopChannel");
}

void HikStream::streamCallback(int, tagUSB_FRAME_INFO* opaque_info, void* user) {
  auto* stream = static_cast<HikStream*>(user);
  if (!stream || !stream->running_.load() || !opaque_info) return;
  auto* info = reinterpret_cast<USB_FRAME_INFO*>(opaque_info);
  if (!info->pBuf || info->dwBufSize == 0) return;
  try {
    RawPacket packet;
    packet.receive_monotonic = std::chrono::steady_clock::now();
    packet.source_frame_number = info->nFrameNum;
    packet.source_stamp = info->nStamp;
    packet.bytes.assign(info->pBuf, info->pBuf + info->dwBufSize);
    stream->callback_(std::move(packet));
  } catch (...) {
    // Exceptions must never cross the C SDK callback boundary.
  }
}

}  // namespace hik_tm56_driver
