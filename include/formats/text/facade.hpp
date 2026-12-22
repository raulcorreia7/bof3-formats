#pragma once

#include "formats/text/abi.h"
#include "sdk/abi.hpp"

#include <cstddef>
#include <cstdint>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace formats::text
{
inline constexpr std::uint32_t kModuleId = 0x1007U;

enum class Encoding : std::uint32_t
{
    Message = FORMATS_TEXT_ENCODING_MESSAGE,
    Name = FORMATS_TEXT_ENCODING_NAME,
    Ascii = FORMATS_TEXT_ENCODING_ASCII,
};

struct TableSlice
{
    std::size_t offset = 0U;
    std::size_t length = 0U;
};

inline bool api_compatible(const formats_text_api_t* api) noexcept
{
    return api != nullptr &&
           sdk::header_compatible(api->header, FORMATS_TEXT_API_VERSION,
                                  sizeof(formats_text_api_t)) &&
           api->decode != nullptr && api->encode != nullptr &&
           api->decode_name_field != nullptr && api->encode_name_field != nullptr &&
           api->lookup_table_entry != nullptr;
}

class Codec
{
  public:
    explicit Codec(const formats_text_api_t* api,
                   const abi_diagnostic_sink_t* diagnostics = nullptr) noexcept
        : m_api(api), m_diagnostics(diagnostics)
    {
    }

    [[nodiscard]] bool valid() const noexcept { return api_compatible(m_api); }

    [[nodiscard]] sdk::Result<std::string> decode(Encoding encoding,
                                                  std::span<const std::uint8_t> raw) const
    {
        if (!valid())
        {
            return fail(ABI_STATUS_INVALID_STATE, "text API table is incompatible", __FILE__,
                        __LINE__);
        }
        formats_text_decode_request_t req{};
        req.header = sdk::header_for<formats_text_decode_request_t>(FORMATS_TEXT_API_VERSION);
        req.encoding = static_cast<std::uint32_t>(encoding);
        req.raw = raw.data();
        req.raw_size = raw.size();
        formats_text_decode_result_t res{};
        const abi_status_t probe = m_api->decode(&req, &res);
        if (probe != ABI_STATUS_OK && probe != ABI_STATUS_BUFFER_TOO_SMALL)
        {
            return fail(probe, "text decode failed", __FILE__, __LINE__);
        }
        std::string out(res.bytes_written, '\0');
        req.out_utf8 = out.data();
        req.out_capacity = out.size();
        const abi_status_t status = m_api->decode(&req, &res);
        if (status != ABI_STATUS_OK)
        {
            return fail(status, "text decode failed", __FILE__, __LINE__);
        }
        out.resize(res.bytes_written);
        return out;
    }

    [[nodiscard]] sdk::Result<std::vector<std::uint8_t>> encode(Encoding encoding,
                                                                std::string_view utf8) const
    {
        if (!valid())
        {
            return fail(ABI_STATUS_INVALID_STATE, "text API table is incompatible", __FILE__,
                        __LINE__);
        }
        formats_text_encode_request_t req{};
        req.header = sdk::header_for<formats_text_encode_request_t>(FORMATS_TEXT_API_VERSION);
        req.encoding = static_cast<std::uint32_t>(encoding);
        req.utf8 = utf8.data();
        req.utf8_size = utf8.size();
        formats_text_encode_result_t res{};
        const abi_status_t probe = m_api->encode(&req, &res);
        if (probe != ABI_STATUS_OK && probe != ABI_STATUS_BUFFER_TOO_SMALL)
        {
            return fail(probe, "text encode failed", __FILE__, __LINE__);
        }
        std::vector<std::uint8_t> out(res.bytes_written, 0U);
        req.out_raw = out.data();
        req.out_capacity = out.size();
        const abi_status_t status = m_api->encode(&req, &res);
        if (status != ABI_STATUS_OK)
        {
            return fail(status, "text encode failed", __FILE__, __LINE__);
        }
        out.resize(res.bytes_written);
        return out;
    }

    [[nodiscard]] sdk::Result<std::string> decode_name_field(
        std::span<const std::uint8_t> field) const
    {
        if (!valid())
        {
            return fail(ABI_STATUS_INVALID_STATE, "text API table is incompatible", __FILE__,
                        __LINE__);
        }
        formats_text_name_decode_request_t req{};
        req.header = sdk::header_for<formats_text_name_decode_request_t>(FORMATS_TEXT_API_VERSION);
        req.field = field.data();
        req.field_width = field.size();
        formats_text_decode_result_t res{};
        const abi_status_t probe = m_api->decode_name_field(&req, &res);
        if (probe != ABI_STATUS_OK && probe != ABI_STATUS_BUFFER_TOO_SMALL)
        {
            return fail(probe, "text decode_name_field failed", __FILE__, __LINE__);
        }
        std::string out(res.bytes_written, '\0');
        req.out_utf8 = out.data();
        req.out_capacity = out.size();
        const abi_status_t status = m_api->decode_name_field(&req, &res);
        if (status != ABI_STATUS_OK)
        {
            return fail(status, "text decode_name_field failed", __FILE__, __LINE__);
        }
        out.resize(res.bytes_written);
        return out;
    }

    [[nodiscard]] sdk::Result<std::vector<std::uint8_t>> encode_name_field(
        std::string_view utf8, std::size_t width) const
    {
        if (!valid())
        {
            return fail(ABI_STATUS_INVALID_STATE, "text API table is incompatible", __FILE__,
                        __LINE__);
        }
        std::vector<std::uint8_t> out(width, 0U);
        formats_text_name_field_request_t req{};
        req.header = sdk::header_for<formats_text_name_field_request_t>(FORMATS_TEXT_API_VERSION);
        req.utf8 = utf8.data();
        req.utf8_size = utf8.size();
        req.out_field = out.data();
        req.field_width = out.size();
        formats_text_encode_result_t res{};
        const abi_status_t status = m_api->encode_name_field(&req, &res);
        if (status != ABI_STATUS_OK)
        {
            return fail(status, "text encode_name_field failed", __FILE__, __LINE__);
        }
        return out;
    }

    [[nodiscard]] sdk::Result<TableSlice> lookup_table_entry(
        std::span<const std::uint8_t> table_data, std::uint32_t entry_count,
        std::uint32_t entry_index, std::uint32_t offset_width = FORMATS_TEXT_TABLE_OFFSET_U16,
        bool stop_at_zero = true) const
    {
        if (!valid())
        {
            return fail(ABI_STATUS_INVALID_STATE, "text API table is incompatible", __FILE__,
                        __LINE__);
        }
        formats_text_table_lookup_request_t req{};
        req.header = sdk::header_for<formats_text_table_lookup_request_t>(FORMATS_TEXT_API_VERSION);
        req.table_data = table_data.data();
        req.table_size = table_data.size();
        req.entry_count = entry_count;
        req.entry_index = entry_index;
        req.offset_width = offset_width;
        req.stop_at_zero = stop_at_zero ? 1U : 0U;
        formats_text_table_lookup_result_t res{};
        const abi_status_t status = m_api->lookup_table_entry(&req, &res);
        if (status != ABI_STATUS_OK)
        {
            return fail(status, "text lookup_table_entry failed", __FILE__, __LINE__);
        }
        return TableSlice{res.offset, res.length};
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

    const formats_text_api_t* m_api;
    const abi_diagnostic_sink_t* m_diagnostics;
};
} // namespace formats::text
