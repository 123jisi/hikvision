#include "tseq_writer.h"

#include <array>
#include <cstring>
#include <stdexcept>

namespace tseq {
namespace {

template <typename T>
void put_le(std::ostream& out, T value) {
    using U = typename std::make_unsigned<T>::type;
    U v = static_cast<U>(value);
    for (std::size_t i = 0; i < sizeof(T); ++i) {
        out.put(static_cast<char>((v >> (i * 8U)) & 0xffU));
    }
}

void put_zeros(std::ostream& out, std::size_t count) {
    static const std::array<char, 128> zeros{};
    while (count != 0) {
        const auto n = count > zeros.size() ? zeros.size() : count;
        out.write(zeros.data(), static_cast<std::streamsize>(n));
        count -= n;
    }
}

}  // namespace

Writer::Writer(const std::string& path, std::uint32_t width, std::uint32_t height,
               std::uint64_t created_unix_ns)
    : stream_(path, std::ios::binary | std::ios::trunc), width_(width), height_(height) {
    if (!stream_) {
        throw std::runtime_error("cannot create temperature sequence: " + path);
    }
    const char magic[8] = {'T', 'S', 'E', 'Q', 'V', '1', '\0', '\0'};
    stream_.write(magic, sizeof(magic));
    put_le<std::uint32_t>(stream_, kFileHeaderBytes);
    put_le<std::uint32_t>(stream_, kVersion);
    put_le<std::uint32_t>(stream_, width_);
    put_le<std::uint32_t>(stream_, height_);
    put_le<std::int32_t>(stream_, kUnitMilliCelsius);
    put_le<std::int32_t>(stream_, kInvalidTemperature);
    put_le<std::uint64_t>(stream_, created_unix_ns);
    put_zeros(stream_, kFileHeaderBytes - 40U);
}

Writer::~Writer() = default;

void Writer::write_frame(const FrameMeta& meta,
                         const std::vector<std::int16_t>& temperatures) {
    const auto expected = static_cast<std::size_t>(width_) * height_;
    if (temperatures.size() != expected) {
        throw std::runtime_error("temperature frame has unexpected dimensions");
    }

    std::vector<std::uint8_t> payload(expected * sizeof(std::int16_t));
    for (std::size_t i = 0; i < expected; ++i) {
        const auto v = static_cast<std::uint16_t>(temperatures[i]);
        payload[i * 2] = static_cast<std::uint8_t>(v & 0xffU);
        payload[i * 2 + 1] = static_cast<std::uint8_t>(v >> 8U);
    }

    put_le<std::uint32_t>(stream_, 0x4d415246U);  // ASCII "FRAM" in file order
    put_le<std::uint32_t>(stream_, kFrameHeaderBytes);
    put_le<std::uint32_t>(stream_, meta.flags);
    put_le<std::uint32_t>(stream_, static_cast<std::uint32_t>(payload.size()));
    put_le<std::uint64_t>(stream_, meta.sequence);
    put_le<std::uint64_t>(stream_, meta.host_monotonic_ns);
    put_le<std::uint64_t>(stream_, meta.host_unix_ns);
    put_le<std::int64_t>(stream_, meta.source_frame_number);
    put_le<std::int64_t>(stream_, meta.source_stamp);
    put_le<std::uint32_t>(stream_, crc32(payload.data(), payload.size()));
    put_le<std::uint32_t>(stream_, 0U);
    stream_.write(reinterpret_cast<const char*>(payload.data()),
                  static_cast<std::streamsize>(payload.size()));
    if (!stream_) {
        throw std::runtime_error("failed writing temperature sequence");
    }
    ++frame_count_;
}

std::uint32_t crc32(const void* data, std::size_t size) {
    std::uint32_t crc = 0xffffffffU;
    const auto* bytes = static_cast<const std::uint8_t*>(data);
    for (std::size_t i = 0; i < size; ++i) {
        crc ^= bytes[i];
        for (int bit = 0; bit < 8; ++bit) {
            const std::uint32_t mask = 0U - (crc & 1U);
            crc = (crc >> 1U) ^ (0xedb88320U & mask);
        }
    }
    return ~crc;
}

}  // namespace tseq
