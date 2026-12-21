#include "formats/memcard/abi.h"
#include "formats/memcard/facade.hpp"

#include <array>
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <vector>

int main()
{
    const auto* api = formats_memcard_api();
    if (api == nullptr)
    {
        return 1;
    }
    const formats::memcard::Codec codec(api);
    std::vector<std::uint8_t> card(FORMATS_MEMCARD_CARD_BYTES);
    std::array<std::uint8_t, FORMATS_MEMCARD_FRAME_BYTES> frame{};

    constexpr int kFormatIterations = 500;
    constexpr int kChecksumIterations = 50000;
    for (int i = 0; i < 10; ++i)
    {
        if (!codec.format_blank(card).has_value())
        {
            return 2;
        }
    }

    const auto format_start = std::chrono::steady_clock::now();
    for (int i = 0; i < kFormatIterations; ++i)
    {
        if (!codec.format_blank(card).has_value())
        {
            return 3;
        }
        frame[i % frame.size()] = static_cast<std::uint8_t>(i);
    }
    const auto format_end = std::chrono::steady_clock::now();
    const auto format_ns =
        std::chrono::duration_cast<std::chrono::nanoseconds>(format_end - format_start).count() /
        kFormatIterations;

    std::uint64_t accum = 0;
    const auto checksum_start = std::chrono::steady_clock::now();
    for (int i = 0; i < kChecksumIterations; ++i)
    {
        frame[0] = static_cast<std::uint8_t>(i);
        auto checksum = codec.frame_checksum(frame);
        if (!checksum.has_value())
        {
            return 4;
        }
        accum += *checksum;
    }
    const auto checksum_end = std::chrono::steady_clock::now();
    const auto checksum_ns =
        std::chrono::duration_cast<std::chrono::nanoseconds>(checksum_end - checksum_start).count() /
        kChecksumIterations;

    std::printf("FORMATS_MEMCARD_BENCH format_avg_ns=%lld checksum_avg_ns=%lld checksum_acc=%llu\n",
                static_cast<long long>(format_ns), static_cast<long long>(checksum_ns),
                static_cast<unsigned long long>(accum));
    return (format_ns < 2000000 && checksum_ns < 10000) ? 0 : 5;
}
