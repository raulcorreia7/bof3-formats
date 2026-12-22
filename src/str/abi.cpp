#include "internal.hpp"

#include <algorithm>
#include <cstring>

namespace formats::str::detail
{
namespace
{
bool IsChunkSeen(const formats_str_reassembler_t& state, std::uint16_t index) noexcept
{
    return (state.received_mask[index / 64U] & (1ULL << (index % 64U))) != 0ULL;
}

void MarkChunkSeen(formats_str_reassembler_t& state, std::uint16_t index) noexcept
{
    state.received_mask[index / 64U] |= (1ULL << (index % 64U));
}

void ClearReassemblerFields(formats_str_reassembler_t* state) noexcept
{
    *state = formats_str_reassembler_t{};
    state->header.abi_version = FORMATS_STR_API_VERSION;
    state->header.struct_size = static_cast<std::uint32_t>(sizeof(*state));
}
} // namespace

abi_status_t ResetReassemblerImpl(formats_str_reassembler_t* state) noexcept
{
    if (state == nullptr)
    {
        return ABI_STATUS_INVALID_ARGUMENT;
    }
    ClearReassemblerFields(state);
    return ABI_STATUS_OK;
}

abi_status_t PushVideoChunkImpl(const formats_str_push_chunk_request_t* request,
                                formats_str_push_chunk_result_t* result) noexcept
{
    if (request == nullptr || result == nullptr || !RequestValid(&request->header, sizeof(*request)))
    {
        return ABI_STATUS_INVALID_ARGUMENT;
    }
    if (request->state == nullptr || request->sector_or_payload == nullptr ||
        request->frame_buffer == nullptr ||
        !RequestValid(&request->state->header, sizeof(*request->state)))
    {
        return ABI_STATUS_INVALID_ARGUMENT;
    }
    std::size_t sub_off = 0U;
    std::size_t pay_off = 0U;
    std::size_t pay_size = 0U;
    if (!ResolveSectorLayout(request->input_size, sub_off, pay_off, pay_size))
    {
        pay_off = 0U;
        pay_size = request->input_size;
    }
    const std::uint8_t* payload = request->sector_or_payload + pay_off;
    formats_str_chunk_header_t chunk{};
    if (!ParseHeaderBytes(payload, pay_size, chunk) || chunk.chunk_count == 0U ||
        chunk.chunk_index >= chunk.chunk_count)
    {
        return ABI_STATUS_CORRUPT_DATA;
    }
    if (chunk.chunk_count > FORMATS_STR_MAX_FRAME_CHUNKS)
    {
        return ABI_STATUS_UNSUPPORTED;
    }
    const std::size_t expected_total =
        chunk.demuxed_size > 0U
            ? static_cast<std::size_t>(chunk.demuxed_size)
            : static_cast<std::size_t>(chunk.chunk_count) * FORMATS_STR_CHUNK_DATA_BYTES;
    if (request->frame_capacity < expected_total)
    {
        return ABI_STATUS_BUFFER_TOO_SMALL;
    }
    const std::size_t avail_chunk = pay_size > FORMATS_STR_CHUNK_HEADER_BYTES
                                        ? std::min(pay_size - FORMATS_STR_CHUNK_HEADER_BYTES,
                                                   std::size_t{FORMATS_STR_CHUNK_DATA_BYTES})
                                        : 0U;
    const std::size_t dst_off =
        static_cast<std::size_t>(chunk.chunk_index) * FORMATS_STR_CHUNK_DATA_BYTES;
    if (dst_off >= expected_total)
    {
        return ABI_STATUS_CORRUPT_DATA;
    }
    const std::size_t copy_bytes = std::min(avail_chunk, expected_total - dst_off);

    InitResultHeader(result);
    formats_str_reassembler_t* st = request->state;
    if (st->active != 0U && st->frame_index != chunk.frame_index)
    {
        result->frame_dropped = 1U;
        ClearReassemblerFields(st);
    }
    if (st->active == 0U)
    {
        ClearReassemblerFields(st);
        st->active = 1U;
        st->frame_index = chunk.frame_index;
        st->chunk_count = chunk.chunk_count;
        st->demuxed_size = static_cast<std::uint32_t>(expected_total);
        st->width = chunk.width;
        st->height = chunk.height;
        st->version = chunk.version;
    }
    if (st->chunk_count != chunk.chunk_count)
    {
        return ABI_STATUS_CORRUPT_DATA;
    }
    if (IsChunkSeen(*st, chunk.chunk_index))
    {
        result->duplicate_chunk = 1U;
        return ABI_STATUS_OK;
    }
    if (copy_bytes > 0U)
    {
        std::memcpy(request->frame_buffer + dst_off, payload + FORMATS_STR_CHUNK_HEADER_BYTES,
                    copy_bytes);
    }
    MarkChunkSeen(*st, chunk.chunk_index);
    st->received_chunks = static_cast<std::uint16_t>(st->received_chunks + 1U);
    st->bytes_written = static_cast<std::uint32_t>(st->bytes_written + copy_bytes);

    if (st->received_chunks == st->chunk_count)
    {
        result->frame_complete = 1U;
        result->completed_frame_index = st->frame_index;
        result->completed_size = st->demuxed_size;
        result->completed_width = st->width;
        result->completed_height = st->height;
        result->completed_version = st->version;
        ClearReassemblerFields(st);
    }
    return ABI_STATUS_OK;
}
} // namespace formats::str::detail

namespace
{
constexpr formats_str_api_t kApi = {
    .header = {.abi_version = FORMATS_STR_API_VERSION,
               .struct_size = static_cast<std::uint32_t>(sizeof(formats_str_api_t))},
    .parse_chunk_header = &formats::str::detail::ParseChunkHeaderImpl,
    .demux_sector = &formats::str::detail::DemuxSectorImpl,
    .reset_reassembler = &formats::str::detail::ResetReassemblerImpl,
    .push_video_chunk = &formats::str::detail::PushVideoChunkImpl,
};
} // namespace

extern "C" FORMATS_STR_PUBLIC const formats_str_api_t* formats_str_api(void)
{
    return &kApi;
}
