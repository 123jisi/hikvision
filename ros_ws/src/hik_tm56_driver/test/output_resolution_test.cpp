#include "hik_tm56_driver/output_resolution.hpp"

#include <gtest/gtest.h>

#include <cmath>
#include <cstdint>
#include <limits>
#include <stdexcept>
#include <vector>

namespace hik_tm56_driver {
namespace {

TEST(OutputResolution, ParsesSupportedProfiles) {
  const auto native = parseOutputResolution("640x512");
  EXPECT_EQ(native.width, 640U);
  EXPECT_EQ(native.height, 512U);
  EXPECT_EQ(native.reduction, 1U);

  const auto half = parseOutputResolution("320x256");
  EXPECT_EQ(half.name, "320x256");
  EXPECT_EQ(half.reduction, 2U);

  const auto quarter = parseOutputResolution("160x128");
  EXPECT_EQ(quarter.reduction, 4U);
  EXPECT_THROW(parseOutputResolution("800x600"), std::invalid_argument);
}

TEST(OutputResolution, AveragesTemperatureBlocksAndIgnoresNonFiniteValues) {
  const std::vector<float> source{
      1.0F, 3.0F, 10.0F, 14.0F,
      5.0F, 7.0F, 18.0F, 22.0F,
      std::numeric_limits<float>::quiet_NaN(), 4.0F, 40.0F, 44.0F,
      8.0F, 12.0F, 48.0F, 52.0F,
  };
  const auto reduced = reduceTemperature(source, 4, 4, 2);
  ASSERT_EQ(reduced.size(), 4U);
  EXPECT_FLOAT_EQ(reduced[0], 4.0F);
  EXPECT_FLOAT_EQ(reduced[1], 16.0F);
  EXPECT_FLOAT_EQ(reduced[2], 8.0F);
  EXPECT_FLOAT_EQ(reduced[3], 46.0F);
}

TEST(OutputResolution, AveragesBgrBlocks) {
  const std::vector<std::uint8_t> source{
      0, 10, 20,  20, 30, 40,
      40, 50, 60, 60, 70, 80,
  };
  const auto reduced = reduceBgr(source, 2, 2, 2);
  ASSERT_EQ(reduced.size(), 3U);
  EXPECT_EQ(reduced[0], 30U);
  EXPECT_EQ(reduced[1], 40U);
  EXPECT_EQ(reduced[2], 50U);
}

}  // namespace
}  // namespace hik_tm56_driver

int main(int argc, char** argv) {
  testing::InitGoogleTest(&argc, argv);
  return RUN_ALL_TESTS();
}
