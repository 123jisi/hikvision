#include "hik_tm56_driver/frame_parser.hpp"

#include <gtest/gtest.h>

#include <chrono>
#include <cstdint>
#include <utility>
#include <vector>

namespace hik_tm56_driver {
namespace {

void putLe16(std::uint8_t* data, std::uint16_t value) {
  data[0] = static_cast<std::uint8_t>(value & 0xffU);
  data[1] = static_cast<std::uint8_t>(value >> 8U);
}

RawPacket syntheticPacket(std::uint16_t raw_temperature) {
  RawPacket packet;
  packet.bytes.assign(kExpectedFrameBytes, 0);
  packet.bytes[0] = static_cast<std::uint8_t>(kVendorMagic & 0xffU);
  packet.bytes[1] = static_cast<std::uint8_t>((kVendorMagic >> 8U) & 0xffU);
  packet.bytes[2] = static_cast<std::uint8_t>((kVendorMagic >> 16U) & 0xffU);
  packet.bytes[3] = static_cast<std::uint8_t>((kVendorMagic >> 24U) & 0xffU);
  for (std::size_t i = 0; i < static_cast<std::size_t>(kSensorWidth) * kSensorHeight;
       ++i) {
    putLe16(packet.bytes.data() + kThermalHeaderBytes + i * 2U, raw_temperature);
  }
  packet.source_frame_number = 42;
  packet.source_stamp = 1234;
  packet.receive_monotonic = std::chrono::steady_clock::now();
  return packet;
}

TEST(FrameParser, ConvertsVendorTemperatureToCelsius) {
  Tm56FrameParser parser;
  auto frame = parser.parse(syntheticPacket(6400));  // 6400 / 64 - 50 = 50 C.
  ASSERT_EQ(frame.width, kSensorWidth);
  ASSERT_EQ(frame.height, kSensorHeight);
  ASSERT_EQ(frame.source_frame_number, 42);
  ASSERT_EQ(frame.temperature_c.size(),
            static_cast<std::size_t>(kSensorWidth) * kSensorHeight);
  EXPECT_FLOAT_EQ(frame.temperature_c.front(), 50.0F);
  EXPECT_FLOAT_EQ(frame.temperature_c.back(), 50.0F);
  EXPECT_EQ(frame.vendor_frame.size(), kExpectedFrameBytes);
}

TEST(FrameParser, RejectsWrongSize) {
  Tm56FrameParser parser;
  RawPacket packet;
  packet.bytes.resize(100);
  try {
    parser.parse(std::move(packet));
    FAIL() << "expected FrameError";
  } catch (const FrameError& error) {
    EXPECT_EQ(error.kind(), FrameErrorKind::kInvalidSize);
  }
}

TEST(FrameParser, RejectsWrongMagic) {
  Tm56FrameParser parser;
  auto packet = syntheticPacket(3200);
  packet.bytes[0] = 0;
  try {
    parser.parse(std::move(packet));
    FAIL() << "expected FrameError";
  } catch (const FrameError& error) {
    EXPECT_EQ(error.kind(), FrameErrorKind::kInvalidMagic);
  }
}

TEST(FrameParser, ConvertsNeutralYuyvToBgr) {
  std::vector<std::uint8_t> yuyv(kYuyvBytes, 128);
  for (std::size_t i = 0; i < yuyv.size(); i += 2U) yuyv[i] = 16;
  std::vector<std::uint8_t> bgr;
  Tm56FrameParser::yuyvToBgr(yuyv.data(), bgr);
  ASSERT_EQ(bgr.size(),
            static_cast<std::size_t>(kSensorWidth) * kSensorHeight * 3U);
  EXPECT_EQ(bgr[0], 0);
  EXPECT_EQ(bgr[1], 0);
  EXPECT_EQ(bgr[2], 0);
}

}  // namespace
}  // namespace hik_tm56_driver

int main(int argc, char** argv) {
  testing::InitGoogleTest(&argc, argv);
  return RUN_ALL_TESTS();
}
