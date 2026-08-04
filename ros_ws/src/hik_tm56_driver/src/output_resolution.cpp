#include "hik_tm56_driver/output_resolution.hpp"

#include <cmath>
#include <limits>
#include <stdexcept>

namespace hik_tm56_driver {
namespace {

void validateReduction(std::size_t source_size, std::uint32_t source_width,
                       std::uint32_t source_height, std::uint32_t channels,
                       std::uint32_t reduction) {
  if (source_width == 0 || source_height == 0 || reduction == 0 ||
      source_width % reduction != 0 || source_height % reduction != 0) {
    throw std::invalid_argument("invalid image dimensions or reduction factor");
  }
  const auto expected = static_cast<std::size_t>(source_width) * source_height * channels;
  if (source_size != expected) {
    throw std::invalid_argument("source image payload does not match its dimensions");
  }
}

}  // namespace

OutputResolution parseOutputResolution(const std::string& value) {
  if (value == "640x512") {
    return {640, 512, 1, "640x512"};
  }
  if (value == "320x256") {
    return {320, 256, 2, "320x256"};
  }
  if (value == "160x128") {
    return {160, 128, 4, "160x128"};
  }
  throw std::invalid_argument(
      "unsupported output resolution '" + value +
      "'; supported profiles: 640x512, 320x256, 160x128");
}

std::vector<float> reduceTemperature(const std::vector<float>& source,
                                     std::uint32_t source_width,
                                     std::uint32_t source_height,
                                     std::uint32_t reduction) {
  validateReduction(source.size(), source_width, source_height, 1, reduction);
  if (reduction == 1) return source;

  const auto output_width = source_width / reduction;
  const auto output_height = source_height / reduction;
  std::vector<float> output(static_cast<std::size_t>(output_width) * output_height);
  for (std::uint32_t output_y = 0; output_y < output_height; ++output_y) {
    for (std::uint32_t output_x = 0; output_x < output_width; ++output_x) {
      double sum = 0.0;
      std::uint32_t count = 0;
      for (std::uint32_t dy = 0; dy < reduction; ++dy) {
        for (std::uint32_t dx = 0; dx < reduction; ++dx) {
          const auto source_x = output_x * reduction + dx;
          const auto source_y = output_y * reduction + dy;
          const float value = source[static_cast<std::size_t>(source_y) * source_width +
                                     source_x];
          if (std::isfinite(value)) {
            sum += value;
            ++count;
          }
        }
      }
      output[static_cast<std::size_t>(output_y) * output_width + output_x] =
          count == 0 ? std::numeric_limits<float>::quiet_NaN()
                     : static_cast<float>(sum / count);
    }
  }
  return output;
}

std::vector<std::uint8_t> reduceBgr(const std::vector<std::uint8_t>& source,
                                    std::uint32_t source_width,
                                    std::uint32_t source_height,
                                    std::uint32_t reduction) {
  validateReduction(source.size(), source_width, source_height, 3, reduction);
  if (reduction == 1) return source;

  const auto output_width = source_width / reduction;
  const auto output_height = source_height / reduction;
  const auto samples = reduction * reduction;
  std::vector<std::uint8_t> output(
      static_cast<std::size_t>(output_width) * output_height * 3U);
  for (std::uint32_t output_y = 0; output_y < output_height; ++output_y) {
    for (std::uint32_t output_x = 0; output_x < output_width; ++output_x) {
      std::uint32_t sums[3]{};
      for (std::uint32_t dy = 0; dy < reduction; ++dy) {
        for (std::uint32_t dx = 0; dx < reduction; ++dx) {
          const auto source_x = output_x * reduction + dx;
          const auto source_y = output_y * reduction + dy;
          const auto source_offset =
              (static_cast<std::size_t>(source_y) * source_width + source_x) * 3U;
          for (std::size_t channel = 0; channel < 3; ++channel) {
            sums[channel] += source[source_offset + channel];
          }
        }
      }
      const auto output_offset =
          (static_cast<std::size_t>(output_y) * output_width + output_x) * 3U;
      for (std::size_t channel = 0; channel < 3; ++channel) {
        output[output_offset + channel] = static_cast<std::uint8_t>(
            (sums[channel] + samples / 2U) / samples);
      }
    }
  }
  return output;
}

}  // namespace hik_tm56_driver
