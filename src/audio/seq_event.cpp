#include "internal.hpp"

namespace formats::audio::detail
{
namespace
{
constexpr std::uint8_t kMetaStatus = 0xFFU;
constexpr std::size_t kVlqMaxBytes = 5U;
constexpr std::uint8_t kVlqMoreBit = 0x80U;
constexpr std::uint8_t kVlqValueMask = 0x7FU;

std::size_t StatusDataBytes(std::uint8_t status) noexcept
{
    switch (status & 0xF0U)
    {
    case 0xC0U:
    case 0xD0U:
        return 1U;
    case 0x80U:
    case 0x90U:
    case 0xA0U:
    case 0xB0U:
    case 0xE0U:
        return 2U;
    default:
        return 0U;
    }
}

bool ReadVlq(const std::uint8_t* data, std::size_t end, std::size_t& cursor,
             std::uint32_t& out_value) noexcept
{
    const std::size_t start = cursor;
    std::uint64_t value = 0U;
    while (true)
    {
        if (cursor >= end)
        {
            return false;
        }
        const std::uint8_t byte = data[cursor++];
        value = (value << 7U) | static_cast<std::uint64_t>(byte & kVlqValueMask);
        if (value > UINT32_MAX)
        {
            return false;
        }
        if ((byte & kVlqMoreBit) == 0U)
        {
            break;
        }
        if ((cursor - start) >= kVlqMaxBytes)
        {
            return false;
        }
    }
    const std::size_t count = cursor - start;
    const bool minimal = (count == 1U) || (value >= (1ULL << (7U * (count - 1U))));
    if (!minimal)
    {
        return false;
    }
    out_value = static_cast<std::uint32_t>(value);
    return true;
}
} // namespace

abi_status_t DecodeSeqEvent(const std::uint8_t* stream, std::size_t stream_size, std::size_t offset,
                            std::uint8_t running_status,
                            formats_audio_seq_event_result_t& out) noexcept
{
    if (offset >= stream_size)
    {
        return ABI_STATUS_INVALID_ARGUMENT;
    }
    std::size_t cursor = offset;
    std::uint32_t delta = 0U;
    if (!ReadVlq(stream, stream_size, cursor, delta) || cursor >= stream_size)
    {
        return ABI_STATUS_CORRUPT_DATA;
    }
    const bool has_status = (stream[cursor] & kVlqMoreBit) != 0U;
    std::uint8_t status = running_status;
    if (has_status)
    {
        status = stream[cursor++];
    }
    if (status == 0U)
    {
        return ABI_STATUS_CORRUPT_DATA;
    }
    InitResultHeader(&out);
    out.delta = delta;
    out.status = status;
    out.channel = status == kMetaStatus ? 0U : static_cast<std::uint8_t>(status & 0x0FU);
    out.status_byte = has_status ? 1U : 0U;
    out.next_running_status = status == kMetaStatus ? running_status : status;
    if (status == kMetaStatus)
    {
        if (cursor >= stream_size)
        {
            return ABI_STATUS_CORRUPT_DATA;
        }
        out.meta_type = stream[cursor++];
        std::uint32_t meta_len = 0U;
        if (!ReadVlq(stream, stream_size, cursor, meta_len) || meta_len > (stream_size - cursor))
        {
            return ABI_STATUS_CORRUPT_DATA;
        }
        out.meta_offset = cursor;
        out.meta_size = meta_len;
        cursor += meta_len;
    }
    else
    {
        const std::size_t wanted = StatusDataBytes(status);
        if (wanted == 0U || wanted > (stream_size - cursor))
        {
            return ABI_STATUS_CORRUPT_DATA;
        }
        out.data1 = stream[cursor];
        if (wanted >= 2U)
        {
            out.data2 = stream[cursor + 1U];
        }
        cursor += wanted;
    }
    out.next_offset = cursor;
    out.end_of_stream = cursor == stream_size ? 1U : 0U;
    return ABI_STATUS_OK;
}

abi_status_t ReadSeqEventImpl(const formats_audio_seq_event_request_t* request,
                              formats_audio_seq_event_result_t* result) noexcept
{
    if (request == nullptr || result == nullptr || !RequestValid(&request->header, sizeof(*request)))
    {
        return ABI_STATUS_INVALID_ARGUMENT;
    }
    if (request->stream == nullptr || request->offset >= request->stream_size)
    {
        return ABI_STATUS_INVALID_ARGUMENT;
    }
    return DecodeSeqEvent(request->stream, request->stream_size, request->offset,
                          request->running_status, *result);
}
} // namespace formats::audio::detail
