#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace hik_tm56_driver {

struct OutputResolution {
  std::uint32_t width = 640;
  std::uint32_t height = 512;
  std::uint32_t reduction = 1;
  std::string name = "640x512";
};

// The TM56 sensor and radiometric stream remain native 640x512. These profiles
// reduce only the ROS-facing temperature and visual images.
OutputResolution parseOutputResolution(const std::string& value);

std::vector<float> reduceTemperature(const std::vector<float>& source,
                                     std::uint32_t source_width,
                                     std::uint32_t source_height,
                                     std::uint32_t reduction);

std::vector<std::uint8_t> reduceBgr(const std::vector<std::uint8_t>& source,
                                    std::uint32_t source_width,
                                    std::uint32_t source_height,
                                    std::uint32_t reduction);

}  // namespace hik_tm56_driver
