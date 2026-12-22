#include "internal.hpp"

namespace formats::str::detail
{
namespace
{
constexpr std::size_t kOffMagic = 0x00U;
constexpr std::size_t kOffType = 0x02U;
constexpr std::size_t kOffChunkIndex = 0x04U;
constexpr std::size_t kOffChunkCount = 0x06U;
constexpr std::size_t kOffFrameIndex = 0x08U;
constexpr std::size_t kOffDemuxedSize = 0x0CU;
constexpr std::size_t kOffWidth = 0x10U;
constexpr std::size_t kOffHeight = 0x12U;
constexpr std::size_t kOffVersion = 0x16U;

std::uint16_t ReadLe16(const std::uint8_t* data) noexcept
{
    return static_cast<std::uint16_t>(static_cast<std::uint16_t>(data[0]) |
                                      (static_cast<std::uint16_t>(data[1]) << 8U));
}

std::uint32_t ReadLe32(const std::uint8_t* data) noexcept
{
    return static_cast<std::uint32_t>(data[0]) | (static_cast<std::uint32_t>(data[1]) << 8U) |
           (static_cast<std::uint32_t>(data[2]) << 16U) |
           (static_cast<std::uint32_t>(data[3]) << 24U);
}
} // namespace

bool ParseHeaderBytes(const std::uint8_t* data, std::size_t size,
                      formats_str_chunk_header_t& out) noexcept
{
    if (size < FORMATS_STR_CHUNK_HEADER_BYTES)
    {
        return false;
    }
    const std::uint32_t magic = ReadLe32(data + kOffMagic);
    if (magic != FORMATS_STR_MDEC_MAGIC)
    {
        return false;
    }
    out = formats_str_chunk_header_t{};
    out.magic = magic;
    out.type = ReadLe16(data + kOffType);
    out.chunk_index = ReadLe16(data + kOffChunkIndex);
    out.chunk_count = ReadLe16(data + kOffChunkCount);
    out.frame_index = ReadLe32(data + kOffFrameIndex);
    out.demuxed_size = ReadLe32(data + kOffDemuxedSize);
    out.width = ReadLe16(data + kOffWidth);
    out.height = ReadLe16(data + kOffHeight);
    out.version = ReadLe16(data + kOffVersion);
    return true;
}

bool ResolveSectorLayout(std::size_t sector_size, std::size_t& subheader_offset,
                         std::size_t& payload_offset, std::size_t& payload_size) noexcept
{
    if (sector_size == FORMATS_STR_RAW_SECTOR_BYTES)
    {
        subheader_offset = FORMATS_STR_RAW_SUBHEADER_OFFSET;
        payload_offset = FORMATS_STR_RAW_SUBHEADER_OFFSET + FORMATS_STR_SUBHEADER_BYTES;
        payload_size = FORMATS_STR_RAW_SECTOR_BYTES - payload_offset;
        return true;
    }
    if (sector_size == FORMATS_STR_XA_SECTOR_BYTES)
    {
        subheader_offset = 0U;
        payload_offset = FORMATS_STR_SUBHEADER_BYTES;
        payload_size = FORMATS_STR_XA_SECTOR_BYTES - payload_offset;
        return true;
    }
    return false;
}

abi_status_t ParseChunkHeaderImpl(const formats_str_parse_header_request_t* request,
                                  formats_str_parse_header_result_t* result) noexcept
{
    if (request == nullptr || result == nullptr || !RequestValid(&request->header, sizeof(*request)))
    {
        return ABI_STATUS_INVALID_ARGUMENT;
    }
    if (request->data == nullptr || request->data_size < FORMATS_STR_CHUNK_HEADER_BYTES)
    {
        return ABI_STATUS_INVALID_ARGUMENT;
    }
    formats_str_chunk_header_t chunk{};
    if (!ParseHeaderBytes(request->data, request->data_size, chunk))
    {
        return ABI_STATUS_CORRUPT_DATA;
    }
    InitResultHeader(result);
    result->chunk = chunk;
    return ABI_STATUS_OK;
}

abi_status_t DemuxSectorImpl(const formats_str_demux_sector_request_t* request,
                             formats_str_demux_sector_result_t* result) noexcept
{
    if (request == nullptr || result == nullptr || !RequestValid(&request->header, sizeof(*request)))
    {
        return ABI_STATUS_INVALID_ARGUMENT;
    }
    if (request->sector == nullptr)
    {
        return ABI_STATUS_INVALID_ARGUMENT;
    }
    std::size_t sub_off = 0U;
    std::size_t pay_off = 0U;
    std::size_t pay_size = 0U;
    if (!ResolveSectorLayout(request->sector_size, sub_off, pay_off, pay_size))
    {
        return ABI_STATUS_INVALID_ARGUMENT;
    }
    const std::uint8_t* sub = request->sector + sub_off;
    const std::uint8_t* payload = request->sector + pay_off;
    InitResultHeader(result);
    result->file = sub[0];
    result->channel = sub[1];
    result->submode = sub[2];
    result->coding = sub[3];
    result->is_form2 = (result->submode & FORMATS_STR_SUBMODE_FORM2) != 0U ? 1U : 0U;
    result->is_eof = (result->submode & FORMATS_STR_SUBMODE_EOF) != 0U ? 1U : 0U;
    result->is_eor = (result->submode & FORMATS_STR_SUBMODE_EOR) != 0U ? 1U : 0U;
    result->payload_offset = static_cast<std::uint32_t>(pay_off);
    result->payload_size = static_cast<std::uint32_t>(pay_size);

    formats_str_chunk_header_t chunk{};
    const bool has_hdr = ParseHeaderBytes(payload, pay_size, chunk);
    if (has_hdr)
    {
        result->has_str_header = 1U;
        result->chunk = chunk;
    }
    if ((result->submode & FORMATS_STR_SUBMODE_VIDEO) != 0U || has_hdr)
    {
        result->kind = FORMATS_STR_SECTOR_VIDEO;
    }
    else if ((result->submode & FORMATS_STR_SUBMODE_AUDIO) != 0U)
    {
        result->kind = FORMATS_STR_SECTOR_AUDIO;
    }
    else if ((result->submode & FORMATS_STR_SUBMODE_DATA) != 0U)
    {
        result->kind = FORMATS_STR_SECTOR_DATA;
    }
    else
    {
        result->kind = FORMATS_STR_SECTOR_EMPTY;
    }
    return ABI_STATUS_OK;
}
} // namespace formats::str::detail
