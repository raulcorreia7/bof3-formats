#pragma once

#include <formats/str/abi.h>
#include <sdk/abi.hpp>

#include <cstdint>
#include <span>
#include <string_view>

namespace formats::str
{
inline constexpr std::uint32_t kModuleId = 0x100AU;
inline constexpr std::size_t kRawSectorBytes = FORMATS_STR_RAW_SECTOR_BYTES;
inline constexpr std::size_t kXaSectorBytes = FORMATS_STR_XA_SECTOR_BYTES;
inline constexpr std::size_t kChunkHeaderBytes = FORMATS_STR_CHUNK_HEADER_BYTES;
inline constexpr std::size_t kChunkDataBytes = FORMATS_STR_CHUNK_DATA_BYTES;
inline constexpr std::uint32_t kMdecMagic = FORMATS_STR_MDEC_MAGIC;

inline bool api_compatible(const formats_str_api_t* api) noexcept
{
    return api != nullptr &&
           sdk::header_compatible(api->header, FORMATS_STR_API_VERSION,
                                  sizeof(formats_str_api_t)) &&
           api->parse_chunk_header != nullptr && api->demux_sector != nullptr &&
           api->reset_reassembler != nullptr && api->push_video_chunk != nullptr;
}

class Codec
{
  public:
    explicit Codec(const formats_str_api_t* api,
                   const abi_diagnostic_sink_t* diagnostics = nullptr) noexcept
        : m_api(api), m_diagnostics(diagnostics)
    {
    }

    [[nodiscard]] bool valid() const noexcept { return api_compatible(m_api); }

    [[nodiscard]] sdk::Result<formats_str_chunk_header_t>
    parse_chunk_header(std::span<const std::uint8_t> data) const
    {
        if (!valid())
        {
            return fail(ABI_STATUS_INVALID_STATE, "str API table is incompatible", __FILE__,
                        __LINE__);
        }
        formats_str_parse_header_request_t req{};
        req.header = sdk::header_for<formats_str_parse_header_request_t>(FORMATS_STR_API_VERSION);
        req.data = data.data();
        req.data_size = data.size();
        formats_str_parse_header_result_t res{};
        const abi_status_t status = m_api->parse_chunk_header(&req, &res);
        if (status != ABI_STATUS_OK)
        {
            return fail(status, "str parse_chunk_header failed", __FILE__, __LINE__);
        }
        if (!sdk::header_compatible(res.header, FORMATS_STR_API_VERSION, sizeof(res)))
        {
            return fail(ABI_STATUS_INVALID_STATE, "str parse header result incompatible", __FILE__,
                        __LINE__);
        }
        return res.chunk;
    }

    [[nodiscard]] sdk::Result<formats_str_demux_sector_result_t>
    demux_sector(std::span<const std::uint8_t> sector) const
    {
        if (!valid())
        {
            return fail(ABI_STATUS_INVALID_STATE, "str API table is incompatible", __FILE__,
                        __LINE__);
        }
        formats_str_demux_sector_request_t req{};
        req.header = sdk::header_for<formats_str_demux_sector_request_t>(FORMATS_STR_API_VERSION);
        req.sector = sector.data();
        req.sector_size = sector.size();
        formats_str_demux_sector_result_t res{};
        const abi_status_t status = m_api->demux_sector(&req, &res);
        if (status != ABI_STATUS_OK)
        {
            return fail(status, "str demux_sector failed", __FILE__, __LINE__);
        }
        if (!sdk::header_compatible(res.header, FORMATS_STR_API_VERSION, sizeof(res)))
        {
            return fail(ABI_STATUS_INVALID_STATE, "str demux sector result incompatible", __FILE__,
                        __LINE__);
        }
        return res;
    }

    [[nodiscard]] sdk::Result<void> reset_reassembler(formats_str_reassembler_t& state) const
    {
        if (!valid())
        {
            return fail(ABI_STATUS_INVALID_STATE, "str API table is incompatible", __FILE__,
                        __LINE__);
        }
        const abi_status_t status = m_api->reset_reassembler(&state);
        if (status != ABI_STATUS_OK)
        {
            return fail(status, "str reset_reassembler failed", __FILE__, __LINE__);
        }
        return {};
    }

    [[nodiscard]] sdk::Result<formats_str_push_chunk_result_t>
    push_video_chunk(formats_str_reassembler_t& state,
                     std::span<const std::uint8_t> sector_or_payload,
                     std::span<std::uint8_t> frame_buffer) const
    {
        if (!valid())
        {
            return fail(ABI_STATUS_INVALID_STATE, "str API table is incompatible", __FILE__,
                        __LINE__);
        }
        formats_str_push_chunk_request_t req{};
        req.header = sdk::header_for<formats_str_push_chunk_request_t>(FORMATS_STR_API_VERSION);
        req.state = &state;
        req.sector_or_payload = sector_or_payload.data();
        req.input_size = sector_or_payload.size();
        req.frame_buffer = frame_buffer.data();
        req.frame_capacity = frame_buffer.size();
        formats_str_push_chunk_result_t res{};
        const abi_status_t status = m_api->push_video_chunk(&req, &res);
        if (status != ABI_STATUS_OK)
        {
            return fail(status, "str push_video_chunk failed", __FILE__, __LINE__);
        }
        if (!sdk::header_compatible(res.header, FORMATS_STR_API_VERSION, sizeof(res)))
        {
            return fail(ABI_STATUS_INVALID_STATE, "str push chunk result incompatible", __FILE__,
                        __LINE__);
        }
        return res;
    }

  private:
    [[nodiscard]] std::unexpected<sdk::Error> fail(abi_status_t status, std::string_view message,
                                                   const char* file,
                                                   std::uint32_t line) const noexcept
    {
        sdk::emit_diagnostic(m_diagnostics, ABI_SEVERITY_ERROR, status, kModuleId, message, 0, file,
                             line);
        return std::unexpected(sdk::Error{status, sdk::status_text(status)});
    }

    const formats_str_api_t* m_api;
    const abi_diagnostic_sink_t* m_diagnostics;
};
} // namespace formats::str
