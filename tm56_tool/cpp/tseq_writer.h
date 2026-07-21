#pragma once

#include <cstdint>
#include <fstream>
#include <string>
#include <vector>

namespace tseq {

constexpr std::uint32_t kVersion = 1;
constexpr std::uint32_t kFileHeaderBytes = 128;
constexpr std::uint32_t kFrameHeaderBytes = 64;
constexpr std::int32_t kUnitMilliCelsius = 100;  // one stored unit is 0.1 C
constexpr std::int16_t kInvalidTemperature = INT16_MIN;

enum FrameFlags : std::uint32_t {
    kFrameValid = 1U << 0,
    kSourceGapBefore = 1U << 1,
    kVendorMagicValid = 1U << 2,
};

struct FrameMeta {
    std::uint32_t flags = 0;
    std::uint64_t sequence = 0;
    std::uint64_t host_monotonic_ns = 0;
    std::uint64_t host_unix_ns = 0;
    std::int64_t source_frame_number = -1;
    std::int64_t source_stamp = -1;
};

class Writer {
public:
    Writer(const std::string& path, std::uint32_t width, std::uint32_t height,
           std::uint64_t created_unix_ns);
    ~Writer();

    Writer(const Writer&) = delete;
    Writer& operator=(const Writer&) = delete;

    void write_frame(const FrameMeta& meta, const std::vector<std::int16_t>& temperatures);
    std::uint64_t frame_count() const { return frame_count_; }

private:
    std::ofstream stream_;
    std::uint32_t width_;
    std::uint32_t height_;
    std::uint64_t frame_count_ = 0;
};

std::uint32_t crc32(const void* data, std::size_t size);

}  // namespace tseq
