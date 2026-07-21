#pragma once

#include "hik_tm56_driver/types.hpp"

#include <stdexcept>
#include <vector>

namespace hik_tm56_driver {

enum class FrameErrorKind { kInvalidSize, kInvalidMagic };

class FrameError : public std::runtime_error {
 public:
  FrameError(FrameErrorKind kind, const std::string& message)
      : std::runtime_error(message), kind_(kind) {}
  FrameErrorKind kind() const { return kind_; }

 private:
  FrameErrorKind kind_;
};

class Tm56FrameParser {
 public:
  ThermalFrame parse(RawPacket&& packet) const;

  static float rawToCelsius(std::uint16_t raw);
  static void yuyvToBgr(const std::uint8_t* yuyv, std::vector<std::uint8_t>& bgr);
};

}  // namespace hik_tm56_driver
