#include "lz77.hpp"

#include <algorithm>
#include <array>

namespace formats::lzss::detail
{
namespace
{
constexpr std::uint32_t kTokensPerFlag = 8U;
constexpr std::uint16_t kFlagMarker = 0xFF00U;
constexpr std::uint16_t kFlagSpentBit = 0x0100U;
constexpr std::uint8_t kPosHighMask = 0xF0U;
constexpr std::uint32_t kPosHighShift = 4U;
constexpr std::uint8_t kLengthMask = 0x0FU;
constexpr std::size_t kPosLowMask = 0xFFU;
constexpr std::size_t kPosHighShiftBits = 8U;
constexpr std::size_t kRingMask = FORMATS_LZSS_RING_BYTES - 1U;

struct Ring
{
    std::array<std::uint8_t, FORMATS_LZSS_RING_BYTES> bytes{};
    std::array<std::uint8_t, FORMATS_LZSS_RING_BYTES> defined{};
    std::size_t cursor = FORMATS_LZSS_RING_START;

    Ring() noexcept
    {
        for (std::size_t i = 0; i < FORMATS_LZSS_RING_START; ++i)
        {
            defined[i] = 1U;
        }
    }

    void Push(std::uint8_t value) noexcept
    {
        bytes[cursor] = value;
        defined[cursor] = 1U;
        cursor = (cursor + 1U) & kRingMask;
    }
};

struct Match
{
    std::size_t position = 0U;
    std::size_t length = 0U;
};

Match LongestMatch(const Ring& ring, const std::uint8_t* ahead, std::size_t remaining) noexcept
{
    const std::size_t limit = std::min<std::size_t>(remaining, FORMATS_LZSS_MAX_MATCH_BYTES);
    Match best{};
    for (std::size_t pos = 0; pos < FORMATS_LZSS_RING_BYTES; ++pos)
    {
        std::size_t len = 0U;
        while (len < limit)
        {
            const std::size_t from = (pos + len) & kRingMask;
            const std::size_t written = (from + FORMATS_LZSS_RING_BYTES - ring.cursor) & kRingMask;
            std::uint8_t byte = 0U;
            if (written < len)
            {
                byte = ahead[written];
            }
            else if (ring.defined[from] != 0U)
            {
                byte = ring.bytes[from];
            }
            else
            {
                break;
            }
            if (byte != ahead[len])
            {
                break;
            }
            ++len;
        }
        if (len > best.length)
        {
            best = {pos, len};
            if (len == limit)
            {
                break;
            }
        }
    }
    return best;
}
} // namespace

abi_status_t DecompressLzss(const std::uint8_t* input, std::size_t input_size,
                            std::uint8_t* output, std::size_t output_size,
                            std::size_t* bytes_written, std::size_t* bytes_consumed) noexcept
{
    if ((input_size > 0U && input == nullptr) || (output_size > 0U && output == nullptr))
    {
        return ABI_STATUS_INVALID_ARGUMENT;
    }
    Ring ring{};
    std::size_t in_pos = 0U;
    std::size_t out_pos = 0U;
    std::uint16_t flags = 0U;
    while (out_pos < output_size)
    {
        flags = static_cast<std::uint16_t>(flags >> 1U);
        if ((flags & kFlagSpentBit) == 0U)
        {
            if (in_pos >= input_size)
            {
                return ABI_STATUS_CORRUPT_DATA;
            }
            flags = static_cast<std::uint16_t>(input[in_pos++] | kFlagMarker);
        }
        if ((flags & 1U) != 0U)
        {
            if (in_pos >= input_size)
            {
                return ABI_STATUS_CORRUPT_DATA;
            }
            const std::uint8_t byte = input[in_pos++];
            output[out_pos++] = byte;
            ring.Push(byte);
            continue;
        }
        if (input_size - in_pos < 2U)
        {
            return ABI_STATUS_CORRUPT_DATA;
        }
        const std::uint8_t low = input[in_pos++];
        const std::uint8_t high = input[in_pos++];
        const std::size_t pos =
            static_cast<std::size_t>(low) |
            (static_cast<std::size_t>(high & kPosHighMask) << kPosHighShift);
        const std::size_t len =
            static_cast<std::size_t>(high & kLengthMask) + FORMATS_LZSS_MIN_MATCH_BYTES;
        for (std::size_t step = 0; step < len; ++step)
        {
            const std::size_t from = (pos + step) & kRingMask;
            if (ring.defined[from] == 0U)
            {
                return ABI_STATUS_CORRUPT_DATA;
            }
            const std::uint8_t byte = ring.bytes[from];
            ring.Push(byte);
            if (out_pos < output_size)
            {
                output[out_pos++] = byte;
            }
        }
    }
    *bytes_written = out_pos;
    *bytes_consumed = in_pos;
    return ABI_STATUS_OK;
}

abi_status_t CompressLzss(const std::uint8_t* input, std::size_t input_size,
                          std::uint8_t* output, std::size_t output_capacity,
                          std::size_t* bytes_written, std::size_t* bytes_needed) noexcept
{
    if (input_size > 0U && input == nullptr)
    {
        return ABI_STATUS_INVALID_ARGUMENT;
    }
    Ring ring{};
    std::size_t in_pos = 0U;
    std::size_t out_pos = 0U;
    std::size_t flag_pos = 0U;
    std::uint32_t tokens = kTokensPerFlag;
    while (in_pos < input_size)
    {
        if (tokens == kTokensPerFlag)
        {
            flag_pos = out_pos;
            if (output != nullptr && out_pos < output_capacity)
            {
                output[out_pos] = 0U;
            }
            ++out_pos;
            tokens = 0U;
        }
        const Match match = LongestMatch(ring, input + in_pos, input_size - in_pos);
        if (match.length >= FORMATS_LZSS_MIN_MATCH_BYTES)
        {
            const std::uint8_t low = static_cast<std::uint8_t>(match.position & kPosLowMask);
            const std::uint8_t high = static_cast<std::uint8_t>(
                ((match.position >> kPosHighShiftBits) << kPosHighShift) |
                (match.length - FORMATS_LZSS_MIN_MATCH_BYTES));
            if (output != nullptr && out_pos < output_capacity)
            {
                output[out_pos] = low;
            }
            if (output != nullptr && (out_pos + 1U) < output_capacity)
            {
                output[out_pos + 1U] = high;
            }
            out_pos += 2U;
            for (std::size_t i = 0; i < match.length; ++i)
            {
                ring.Push(input[in_pos + i]);
            }
            in_pos += match.length;
        }
        else
        {
            if (output != nullptr && flag_pos < output_capacity)
            {
                output[flag_pos] |= static_cast<std::uint8_t>(1U << tokens);
            }
            const std::uint8_t byte = input[in_pos++];
            if (output != nullptr && out_pos < output_capacity)
            {
                output[out_pos] = byte;
            }
            ++out_pos;
            ring.Push(byte);
        }
        ++tokens;
    }
    *bytes_needed = out_pos;
    if (out_pos > output_capacity)
    {
        *bytes_written = 0U;
        return ABI_STATUS_BUFFER_TOO_SMALL;
    }
    *bytes_written = out_pos;
    return ABI_STATUS_OK;
}
} // namespace formats::lzss::detail
