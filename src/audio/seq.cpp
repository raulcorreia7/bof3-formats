#include "internal.hpp"

#include <cstring>

namespace formats::audio::detail
{
namespace
{
constexpr std::uint8_t kSepMagic[4] = {'p', 'Q', 'E', 'S'};
constexpr std::uint16_t kSepVersion = 0U;
constexpr std::uint8_t kMetaStatus = 0xFFU;
constexpr std::uint8_t kMetaEndOfTrack = 0x2FU;
constexpr std::size_t kSeqSharedOffset = 8U;
constexpr std::size_t kSeqEntryDataSizeOffset = 9U;
constexpr std::size_t kMinSepBytes =
    FORMATS_AUDIO_SEQ_SEP_HEADER_BYTES + FORMATS_AUDIO_SEQ_ENTRY_HEADER_BYTES;

bool SepTilesExact(const std::uint8_t* data, std::size_t size) noexcept
{
    if (size < kMinSepBytes || ReadBe16(data + 4U) != kSepVersion)
    {
        return false;
    }
    std::size_t at = FORMATS_AUDIO_SEQ_SEP_HEADER_BYTES;
    std::uint32_t count = 0U;
    while (at < size)
    {
        const std::size_t remaining = size - at;
        if (remaining < FORMATS_AUDIO_SEQ_ENTRY_HEADER_BYTES)
        {
            return false;
        }
        const std::uint32_t data_size = ReadBe32(data + at + kSeqEntryDataSizeOffset);
        if (data_size > remaining - FORMATS_AUDIO_SEQ_ENTRY_HEADER_BYTES)
        {
            return false;
        }
        at += FORMATS_AUDIO_SEQ_ENTRY_HEADER_BYTES + data_size;
        ++count;
    }
    return count > 0U && at == size;
}

bool DetectFormat(const std::uint8_t* data, std::size_t size, std::uint32_t hint,
                  std::uint32_t& out_format) noexcept
{
    if (hint == FORMATS_AUDIO_SEQ_FORMAT_SEP)
    {
        if (!SepTilesExact(data, size))
        {
            return false;
        }
        out_format = FORMATS_AUDIO_SEQ_FORMAT_SEP;
        return true;
    }
    if (hint == FORMATS_AUDIO_SEQ_FORMAT_SEQ)
    {
        if (size < FORMATS_AUDIO_SEQ_FILE_HEADER_BYTES)
        {
            return false;
        }
        out_format = FORMATS_AUDIO_SEQ_FORMAT_SEQ;
        return true;
    }
    if (hint != FORMATS_AUDIO_SEQ_FORMAT_AUTO)
    {
        return false;
    }
    if (SepTilesExact(data, size))
    {
        out_format = FORMATS_AUDIO_SEQ_FORMAT_SEP;
        return true;
    }
    if (size >= FORMATS_AUDIO_SEQ_FILE_HEADER_BYTES)
    {
        out_format = FORMATS_AUDIO_SEQ_FORMAT_SEQ;
        return true;
    }
    return false;
}

abi_status_t ParseEntries(const std::uint8_t* data, std::size_t size, std::uint32_t format,
                          formats_audio_seq_info_t* out_array, std::size_t capacity,
                          std::uint32_t& out_count, std::uint32_t& out_written) noexcept
{
    out_count = 0U;
    out_written = 0U;
    if (format == FORMATS_AUDIO_SEQ_FORMAT_SEQ)
    {
        formats_audio_seq_info_t info{};
        info.resolution = ReadBe16(data + kSeqSharedOffset);
        info.tempo_us = ReadBe24(data + kSeqSharedOffset + 2U);
        info.time_num = data[kSeqSharedOffset + 5U];
        info.time_den = data[kSeqSharedOffset + 6U];
        info.data_offset = FORMATS_AUDIO_SEQ_FILE_HEADER_BYTES;
        info.data_size = static_cast<std::uint32_t>(size - FORMATS_AUDIO_SEQ_FILE_HEADER_BYTES);
        out_count = 1U;
        if (capacity > 0U && out_array != nullptr)
        {
            out_array[0] = info;
            out_written = 1U;
        }
        return ABI_STATUS_OK;
    }
    std::size_t at = FORMATS_AUDIO_SEQ_SEP_HEADER_BYTES;
    while (at < size)
    {
        const std::uint32_t data_size = ReadBe32(data + at + kSeqEntryDataSizeOffset);
        formats_audio_seq_info_t info{};
        info.seq_id = ReadBe16(data + at);
        info.resolution = ReadBe16(data + at + 2U);
        info.tempo_us = ReadBe24(data + at + 4U);
        info.time_num = data[at + 7U];
        info.time_den = data[at + 8U];
        info.data_offset = static_cast<std::uint32_t>(at + FORMATS_AUDIO_SEQ_ENTRY_HEADER_BYTES);
        info.data_size = data_size;
        if (out_written < capacity && out_array != nullptr)
        {
            out_array[out_written++] = info;
        }
        ++out_count;
        at += FORMATS_AUDIO_SEQ_ENTRY_HEADER_BYTES + data_size;
    }
    return ABI_STATUS_OK;
}
} // namespace

abi_status_t ParseSeqHeaderImpl(const formats_audio_seq_parse_request_t* request,
                                formats_audio_seq_parse_result_t* result) noexcept
{
    if (request == nullptr || result == nullptr || !RequestValid(&request->header, sizeof(*request)))
    {
        return ABI_STATUS_INVALID_ARGUMENT;
    }
    if (request->data == nullptr || request->data_size < FORMATS_AUDIO_SEQ_SEP_HEADER_BYTES ||
        (request->sequences == nullptr && request->sequence_capacity > 0U))
    {
        return ABI_STATUS_INVALID_ARGUMENT;
    }
    if (std::memcmp(request->data, kSepMagic, sizeof(kSepMagic)) != 0)
    {
        return ABI_STATUS_CORRUPT_DATA;
    }
    std::uint32_t format = 0U;
    if (!DetectFormat(request->data, request->data_size, request->format_hint, format))
    {
        return ABI_STATUS_CORRUPT_DATA;
    }
    InitResultHeader(result);
    result->format = format;
    result->version = format == FORMATS_AUDIO_SEQ_FORMAT_SEQ ? ReadBe32(request->data + 4U)
                                                             : ReadBe16(request->data + 4U);
    return ParseEntries(request->data, request->data_size, format, request->sequences,
                        request->sequence_capacity, result->sequence_count,
                        result->sequences_written);
}

abi_status_t ValidateSeqImpl(const formats_audio_seq_validate_request_t* request,
                             formats_audio_seq_validate_result_t* result) noexcept
{
    if (request == nullptr || result == nullptr || !RequestValid(&request->header, sizeof(*request)))
    {
        return ABI_STATUS_INVALID_ARGUMENT;
    }
    if (request->data == nullptr || request->data_size < FORMATS_AUDIO_SEQ_SEP_HEADER_BYTES)
    {
        return ABI_STATUS_INVALID_ARGUMENT;
    }
    if (std::memcmp(request->data, kSepMagic, sizeof(kSepMagic)) != 0)
    {
        return ABI_STATUS_CORRUPT_DATA;
    }
    std::uint32_t format = 0U;
    if (!DetectFormat(request->data, request->data_size, request->format_hint, format))
    {
        return ABI_STATUS_CORRUPT_DATA;
    }
    InitResultHeader(result);
    std::uint32_t problem = FORMATS_AUDIO_SEQ_PROBLEM_NONE;
    std::uint32_t total_events = 0U;
    std::uint32_t seq_count = 0U;
    std::size_t at = format == FORMATS_AUDIO_SEQ_FORMAT_SEQ ? 0U : FORMATS_AUDIO_SEQ_SEP_HEADER_BYTES;
    while (at < request->data_size)
    {
        std::size_t stream_off = 0U;
        std::size_t stream_len = 0U;
        if (format == FORMATS_AUDIO_SEQ_FORMAT_SEQ)
        {
            stream_off = FORMATS_AUDIO_SEQ_FILE_HEADER_BYTES;
            stream_len = request->data_size - stream_off;
            at = request->data_size;
        }
        else
        {
            stream_off = at + FORMATS_AUDIO_SEQ_ENTRY_HEADER_BYTES;
            stream_len = ReadBe32(request->data + at + kSeqEntryDataSizeOffset);
            at = stream_off + stream_len;
        }
        ++seq_count;
        const std::uint8_t* stream = request->data + stream_off;
        std::size_t cursor = 0U;
        std::uint8_t running = 0U;
        bool last_is_end = false;
        while (cursor < stream_len)
        {
            formats_audio_seq_event_result_t ev{};
            const abi_status_t st = DecodeSeqEvent(stream, stream_len, cursor, running, ev);
            if (st != ABI_STATUS_OK)
            {
                return st;
            }
            if (ev.status_byte == 0U && running == 0U && problem == FORMATS_AUDIO_SEQ_PROBLEM_NONE)
            {
                problem = FORMATS_AUDIO_SEQ_PROBLEM_UNRUNNABLE_STATUS;
            }
            if (ev.status_byte != 0U && ev.status == running &&
                problem == FORMATS_AUDIO_SEQ_PROBLEM_NONE)
            {
                problem = FORMATS_AUDIO_SEQ_PROBLEM_REDUNDANT_STATUS;
            }
            running = ev.next_running_status;
            last_is_end = (ev.status == kMetaStatus && ev.meta_type == kMetaEndOfTrack);
            cursor = ev.next_offset;
            ++total_events;
        }
        if (!last_is_end && problem == FORMATS_AUDIO_SEQ_PROBLEM_NONE)
        {
            problem = FORMATS_AUDIO_SEQ_PROBLEM_NO_END_OF_TRACK;
        }
    }
    result->sequence_count = seq_count;
    result->event_count = total_events;
    result->problem_code = problem;
    result->valid = problem == FORMATS_AUDIO_SEQ_PROBLEM_NONE ? 1U : 0U;
    return ABI_STATUS_OK;
}
} // namespace formats::audio::detail
