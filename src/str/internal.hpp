#pragma once

#include <formats/str/abi.h>

#include <cstddef>
#include <cstdint>

namespace formats::str::detail
{
inline bool RequestValid(const abi_header_t* header, std::size_t minimum_size) noexcept
{
    return abi_header_compatible(header, FORMATS_STR_API_VERSION,
                                 static_cast<std::uint32_t>(minimum_size)) != 0;
}

template <typename Result> void InitResultHeader(Result* result) noexcept
{
    *result = Result{};
    result->header.abi_version = FORMATS_STR_API_VERSION;
    result->header.struct_size = static_cast<std::uint32_t>(sizeof(Result));
}

bool ParseHeaderBytes(const std::uint8_t* data, std::size_t size,
                      formats_str_chunk_header_t& out) noexcept;
bool ResolveSectorLayout(std::size_t sector_size, std::size_t& subheader_offset,
                         std::size_t& payload_offset, std::size_t& payload_size) noexcept;

abi_status_t ParseChunkHeaderImpl(const formats_str_parse_header_request_t* request,
                                  formats_str_parse_header_result_t* result) noexcept;
abi_status_t DemuxSectorImpl(const formats_str_demux_sector_request_t* request,
                             formats_str_demux_sector_result_t* result) noexcept;
abi_status_t ResetReassemblerImpl(formats_str_reassembler_t* state) noexcept;
abi_status_t PushVideoChunkImpl(const formats_str_push_chunk_request_t* request,
                                formats_str_push_chunk_result_t* result) noexcept;
} // namespace formats::str::detail
