#include "hik_tm56_driver/frame_parser.hpp"

#include <algorithm>
#include <sstream>

namespace hik_tm56_driver {
namespace {

std::uint32_t readLe32(const std::uint8_t* data) {
  return static_cast<std::uint32_t>(data[0]) |
         (static_cast<std::uint32_t>(data[1]) << 8U) |
         (static_cast<std::uint32_t>(data[2]) << 16U) |
         (static_cast<std::uint32_t>(data[3]) << 24U);
}

std::uint8_t clampByte(int value) {
  return static_cast<std::uint8_t>(std::clamp(value, 0, 255));
}

}  // namespace

float Tm56FrameParser::rawToCelsius(std::uint16_t raw) {
  return static_cast<float>(raw) / 64.0F - 50.0F;
}

ThermalFrame Tm56FrameParser::parse(RawPacket&& packet) const {
  if (packet.bytes.size() != kExpectedFrameBytes) {
    std::ostringstream message;
    message << "invalid TM56 frame size: got " << packet.bytes.size() << ", expected "
            << kExpectedFrameBytes;
    throw FrameError(FrameErrorKind::kInvalidSize, message.str());
  }
  if (readLe32(packet.bytes.data()) != kVendorMagic) {
    throw FrameError(FrameErrorKind::kInvalidMagic, "invalid TM56 vendor frame magic");
  }

  ThermalFrame frame;
  frame.width = kSensorWidth;
  frame.height = kSensorHeight;
  frame.source_frame_number = packet.source_frame_number;
  frame.source_stamp = packet.source_stamp;
  frame.receive_monotonic = packet.receive_monotonic;
  frame.temperature_c.resize(static_cast<std::size_t>(kSensorWidth) * kSensorHeight);
  const auto* temperature = packet.bytes.data() + kThermalHeaderBytes;
  for (std::size_t i = 0; i < frame.temperature_c.size(); ++i) {
    const std::uint16_t raw = static_cast<std::uint16_t>(temperature[i * 2U]) |
                              (static_cast<std::uint16_t>(temperature[i * 2U + 1U]) << 8U);
    frame.temperature_c[i] = rawToCelsius(raw);
  }
  frame.vendor_frame = std::move(packet.bytes);
  return frame;
}

void Tm56FrameParser::yuyvToBgr(const std::uint8_t* yuyv,
                                std::vector<std::uint8_t>& bgr) {
  if (!yuyv) throw std::invalid_argument("YUYV input pointer is null");
  bgr.resize(static_cast<std::size_t>(kSensorWidth) * kSensorHeight * 3U);
  std::size_t output = 0;
  for (std::size_t input = 0; input < kYuyvBytes; input += 4U) {
    const int y0 = static_cast<int>(yuyv[input]);
    const int u = static_cast<int>(yuyv[input + 1U]) - 128;
    const int y1 = static_cast<int>(yuyv[input + 2U]);
    const int v = static_cast<int>(yuyv[input + 3U]) - 128;
    const auto append = [&](int y) {
      const int c = std::max(0, y - 16);
      bgr[output++] = clampByte((298 * c + 516 * u + 128) >> 8);
      bgr[output++] = clampByte((298 * c - 100 * u - 208 * v + 128) >> 8);
      bgr[output++] = clampByte((298 * c + 409 * v + 128) >> 8);
    };
    append(y0);
    append(y1);
  }
}

}  // namespace hik_tm56_driver
