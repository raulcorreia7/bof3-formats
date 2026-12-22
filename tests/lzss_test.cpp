#include "formats/lzss/abi.h"
#include "formats/lzss/facade.hpp"

#include <array>
#include <cassert>
#include <cstdint>
#include <cstdio>
#include <vector>

namespace
{
std::vector<std::uint8_t> MakeSampleData()
{
    std::vector<std::uint8_t> data;
    data.insert(data.end(), 300U, 0U);
    for (std::uint32_t i = 0; i < 200U; ++i)
    {
        data.push_back(static_cast<std::uint8_t>((i * 7U) % 31U));
    }
    for (std::uint32_t i = 0; i < 40U; ++i)
    {
        data.push_back(5U);
        data.push_back(6U);
        data.push_back(7U);
    }
    for (std::uint32_t i = 0; i < 64U; ++i)
    {
        const std::uint32_t mixed = i * 2654435761U;
        data.push_back(static_cast<std::uint8_t>(mixed >> 24U));
    }
    return data;
}

void TestLzssRoundTrip()
{
    const formats::lzss::Codec codec(formats_lzss_api());
    assert(codec.valid());

    const auto sample = MakeSampleData();
    std::vector<std::uint8_t> packed(sample.size() * 2U);
    auto packed_size = codec.compress_lzss(sample, packed);
    assert(packed_size.has_value());
    assert(*packed_size < sample.size());

    std::vector<std::uint8_t> unpacked(sample.size());
    auto stats = codec.decompress_lzss(
        std::span<const std::uint8_t>(packed).first(*packed_size), unpacked);
    assert(stats.has_value());
    assert(stats->bytes_written == sample.size());
    assert(stats->bytes_consumed == *packed_size);
    assert(unpacked == sample);

    const std::array<std::uint8_t, 3> bad_ring = {0U, 0xFFU, 0x10U};
    std::array<std::uint8_t, FORMATS_LZSS_MIN_MATCH_BYTES> out{};
    auto bad_res = codec.decompress_lzss(bad_ring, out);
    assert(!bad_res.has_value() && bad_res.error().status == ABI_STATUS_CORRUPT_DATA);

    const std::array<std::uint8_t, 3> short_stream = {0xFFU, 1U, 2U};
    std::array<std::uint8_t, 4> short_out{};
    auto short_res = codec.decompress_lzss(short_stream, short_out);
    assert(!short_res.has_value() && short_res.error().status == ABI_STATUS_CORRUPT_DATA);
}

void TestLz77RoundTrip()
{
    const formats::lzss::Codec codec(formats_lzss_api());
    const auto sample = MakeSampleData();
    std::vector<std::uint8_t> packed(sample.size() * 2U + FORMATS_LZ77_HEADER_BYTES);
    auto packed_size = codec.compress_lz77(sample, packed);
    assert(packed_size.has_value());
    assert(*packed_size < sample.size());

    const auto stream = std::span<const std::uint8_t>(packed).first(*packed_size);
    auto declared = codec.peek_lz77_size(stream);
    assert(declared.has_value() && *declared == sample.size());

    std::vector<std::uint8_t> unpacked(sample.size());
    auto stats = codec.decompress_lz77(stream, unpacked);
    assert(stats.has_value());
    assert(stats->bytes_written == sample.size());
    assert(unpacked == sample);

    std::vector<std::uint8_t> tiny(4U);
    auto small_res = codec.decompress_lz77(stream, tiny);
    assert(!small_res.has_value() && small_res.error().status == ABI_STATUS_BUFFER_TOO_SMALL);

    std::vector<std::uint8_t> bad_marker(packed.begin(),
                                         packed.begin() + static_cast<std::ptrdiff_t>(*packed_size));
    bad_marker[4] = 0x00U;
    auto bad_res = codec.peek_lz77_size(bad_marker);
    assert(!bad_res.has_value() && bad_res.error().status == ABI_STATUS_CORRUPT_DATA);
}
} // namespace

int main()
{
    TestLzssRoundTrip();
    TestLz77RoundTrip();
    std::printf("FORMATS_LZSS_TEST_OK\n");
    return 0;
}
