#include "lz77.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>

namespace formats::lzss::detail
{
namespace
{
constexpr std::size_t kSizeFieldBytes = 4U;
constexpr std::size_t kMarkerOffsetBytes = 4U;
constexpr std::uint8_t kEndMarker = 0xFFU;
constexpr std::uint8_t kLiteralFlag = 0x10U;
constexpr std::uint8_t kLiteralCountMask = 0x1FU;
constexpr std::size_t kLiteralCountBase = 0x20U;
constexpr std::size_t kLiteralExtendedCount = 16U;
constexpr std::size_t kMaxExtensionBytes = 0xFFU;
constexpr std::size_t kMaxLiteralRun = kLiteralExtendedCount + kMaxExtensionBytes;
constexpr std::uint8_t kDistanceHighMask = 0xE0U;
constexpr std::uint32_t kDistanceHighShift = 3U;
constexpr std::uint8_t kLengthMask = 0x0FU;
constexpr std::size_t kMaxSearchDistance = FORMATS_LZ77_WINDOW_BYTES - 1U;
constexpr std::uint32_t kByteMask = 0xFFU;
constexpr std::uint32_t kShiftByte1 = 8U;
constexpr std::uint32_t kShiftByte2 = 16U;
constexpr std::uint32_t kShiftByte3 = 24U;

std::uint16_t ReadLe16(const std::uint8_t* data) noexcept
{
    return static_cast<std::uint16_t>(static_cast<std::uint16_t>(data[0]) |
                                      static_cast<std::uint16_t>(data[1]) << kShiftByte1);
}

std::uint32_t ReadLe32(const std::uint8_t* data) noexcept
{
    return static_cast<std::uint32_t>(data[0]) |
           (static_cast<std::uint32_t>(data[1]) << kShiftByte1) |
           (static_cast<std::uint32_t>(data[2]) << kShiftByte2) |
           (static_cast<std::uint32_t>(data[3]) << kShiftByte3);
}

void WriteLe16(std::uint8_t* data, std::uint16_t value) noexcept
{
    data[0] = static_cast<std::uint8_t>(value & kByteMask);
    data[1] = static_cast<std::uint8_t>((value >> kShiftByte1) & kByteMask);
}

void WriteLe32(std::uint8_t* data, std::uint32_t value) noexcept
{
    data[0] = static_cast<std::uint8_t>(value & kByteMask);
    data[1] = static_cast<std::uint8_t>((value >> kShiftByte1) & kByteMask);
    data[2] = static_cast<std::uint8_t>((value >> kShiftByte2) & kByteMask);
    data[3] = static_cast<std::uint8_t>((value >> kShiftByte3) & kByteMask);
}

struct Writer
{
    std::uint8_t* data = nullptr;
    std::size_t capacity = 0U;
    std::size_t count = 0U;

    void Put(std::uint8_t byte) noexcept
    {
        if (data != nullptr && count < capacity)
        {
            data[count] = byte;
        }
        ++count;
    }
};

void FlushLiterals(Writer* writer, const std::uint8_t* lit_start, std::size_t lit_len) noexcept
{
    if (lit_len == 0U)
    {
        return;
    }
    if (lit_len < kLiteralExtendedCount)
    {
        writer->Put(static_cast<std::uint8_t>((kLiteralCountBase - lit_len) | kLiteralFlag));
    }
    else
    {
        writer->Put(kLiteralFlag);
        writer->Put(static_cast<std::uint8_t>(lit_len - kLiteralExtendedCount));
    }
    for (std::size_t i = 0; i < lit_len; ++i)
    {
        writer->Put(lit_start[i]);
    }
}

struct Match
{
    std::size_t length = 0U;
    std::size_t distance = 0U;
};

Match BestMatch(const std::uint8_t* input, std::size_t input_size, std::size_t pos) noexcept
{
    const std::size_t limit = std::min<std::size_t>(input_size - pos, FORMATS_LZ77_MAX_MATCH_BYTES);
    if (limit < FORMATS_LZ77_MIN_MATCH_BYTES)
    {
        return {};
    }
    const std::size_t max_dist = std::min(pos, kMaxSearchDistance);
    Match best{};
    for (std::size_t dist = 1U; dist <= max_dist; ++dist)
    {
        const std::size_t start = pos - dist;
        if (input[start] != input[pos])
        {
            continue;
        }
        std::size_t len = 1U;
        while (len < limit && input[start + len] == input[pos + len])
        {
            ++len;
        }
        if (len >= FORMATS_LZ77_MIN_MATCH_BYTES && len > best.length)
        {
            best = {len, dist};
            if (len == limit)
            {
                break;
            }
        }
    }
    return best;
}
} // namespace

abi_status_t PeekLz77Size(const std::uint8_t* input, std::size_t input_size,
                          std::uint32_t* decoded_size, std::uint16_t* marker) noexcept
{
    if (input == nullptr || input_size < FORMATS_LZ77_HEADER_BYTES)
    {
        return ABI_STATUS_CORRUPT_DATA;
    }
    *decoded_size = ReadLe32(input);
    *marker = ReadLe16(input + kMarkerOffsetBytes);
    if (*marker != FORMATS_LZ77_HEADER_MARKER)
    {
        return ABI_STATUS_CORRUPT_DATA;
    }
    return ABI_STATUS_OK;
}

abi_status_t DecompressLz77(const std::uint8_t* input, std::size_t input_size,
                            std::uint8_t* output, std::size_t output_size,
                            std::size_t* bytes_written, std::size_t* bytes_consumed) noexcept
{
    std::uint32_t declared = 0U;
    std::uint16_t marker = 0U;
    const abi_status_t hdr_status = PeekLz77Size(input, input_size, &declared, &marker);
    if (hdr_status != ABI_STATUS_OK)
    {
        return hdr_status;
    }
    if (declared > output_size)
    {
        return ABI_STATUS_BUFFER_TOO_SMALL;
    }
    if (declared > 0U && output == nullptr)
    {
        return ABI_STATUS_INVALID_ARGUMENT;
    }
    std::size_t in_pos = FORMATS_LZ77_HEADER_BYTES;
    std::size_t out_pos = 0U;
    while (in_pos < input_size)
    {
        const std::uint8_t ctrl = input[in_pos++];
        if (ctrl == kEndMarker)
        {
            break;
        }
        if ((ctrl & kLiteralFlag) != 0U)
        {
            std::size_t len = kLiteralCountBase - (ctrl & kLiteralCountMask);
            if (len == kLiteralExtendedCount)
            {
                if (in_pos >= input_size)
                {
                    return ABI_STATUS_CORRUPT_DATA;
                }
                len += input[in_pos++];
            }
            if (len > input_size - in_pos || len > declared - out_pos)
            {
                return ABI_STATUS_CORRUPT_DATA;
            }
            for (std::size_t i = 0; i < len; ++i)
            {
                output[out_pos++] = input[in_pos++];
            }
        }
        else
        {
            if (in_pos >= input_size)
            {
                return ABI_STATUS_CORRUPT_DATA;
            }
            const std::size_t low =
                ((static_cast<std::size_t>(ctrl & kDistanceHighMask)) << kDistanceHighShift) |
                input[in_pos++];
            const std::size_t distance = FORMATS_LZ77_WINDOW_BYTES - low;
            const std::uint8_t len_code = static_cast<std::uint8_t>(ctrl & kLengthMask);
            std::size_t len = static_cast<std::size_t>(len_code) + FORMATS_LZ77_MIN_MATCH_BYTES;
            if (len_code == kLengthMask)
            {
                if (in_pos >= input_size)
                {
                    return ABI_STATUS_CORRUPT_DATA;
                }
                len += input[in_pos++];
            }
            if (distance > out_pos || len > declared - out_pos)
            {
                return ABI_STATUS_CORRUPT_DATA;
            }
            for (std::size_t i = 0; i < len; ++i)
            {
                const std::uint8_t value = output[out_pos - distance];
                output[out_pos++] = value;
            }
        }
    }
    if (out_pos != declared)
    {
        return ABI_STATUS_CORRUPT_DATA;
    }
    *bytes_written = out_pos;
    *bytes_consumed = in_pos;
    return ABI_STATUS_OK;
}

abi_status_t CompressLz77(const std::uint8_t* input, std::size_t input_size,
                          std::uint8_t* output, std::size_t output_capacity,
                          std::size_t* bytes_written, std::size_t* bytes_needed) noexcept
{
    if ((input_size > 0U && input == nullptr) ||
        input_size > static_cast<std::size_t>(UINT32_MAX))
    {
        return ABI_STATUS_INVALID_ARGUMENT;
    }
    Writer writer{output, output_capacity, 0U};
    if (output != nullptr && output_capacity >= FORMATS_LZ77_HEADER_BYTES)
    {
        WriteLe32(output, static_cast<std::uint32_t>(input_size));
        WriteLe16(output + kSizeFieldBytes, FORMATS_LZ77_HEADER_MARKER);
    }
    writer.count = FORMATS_LZ77_HEADER_BYTES;
    std::size_t pos = 0U;
    std::size_t lit_start = 0U;
    std::size_t lit_len = 0U;
    while (pos < input_size)
    {
        const Match current = BestMatch(input, input_size, pos);
        if (current.length >= FORMATS_LZ77_MIN_MATCH_BYTES)
        {
            FlushLiterals(&writer, input + lit_start, lit_len);
            lit_len = 0U;
            const std::size_t low = FORMATS_LZ77_WINDOW_BYTES - current.distance;
            const std::size_t extra = current.length - FORMATS_LZ77_MIN_MATCH_BYTES;
            const std::size_t clamped = std::min<std::size_t>(extra, kLengthMask);
            writer.Put(static_cast<std::uint8_t>(
                ((low >> kDistanceHighShift) & kDistanceHighMask) | clamped));
            writer.Put(static_cast<std::uint8_t>(low & kByteMask));
            if (extra >= kLengthMask)
            {
                writer.Put(static_cast<std::uint8_t>(extra - kLengthMask));
            }
            pos += current.length;
            continue;
        }
        if (lit_len == 0U)
        {
            lit_start = pos;
        }
        ++lit_len;
        ++pos;
        if (lit_len == kMaxLiteralRun)
        {
            FlushLiterals(&writer, input + lit_start, lit_len);
            lit_len = 0U;
        }
    }
    FlushLiterals(&writer, input + lit_start, lit_len);
    writer.Put(kEndMarker);
    *bytes_needed = writer.count;
    *bytes_written = (writer.count > output_capacity) ? 0U : writer.count;
    return (writer.count > output_capacity) ? ABI_STATUS_BUFFER_TOO_SMALL : ABI_STATUS_OK;
}
} // namespace formats::lzss::detail
