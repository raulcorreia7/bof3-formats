#pragma once

#include "formats/lzss/abi.h"
#include "sdk/abi.hpp"

#include <cstdint>
#include <span>
#include <string_view>

namespace formats::lzss
{
inline constexpr std::size_t kRingBytes = FORMATS_LZSS_RING_BYTES;
inline constexpr std::size_t kRingStart = FORMATS_LZSS_RING_START;
inline constexpr std::size_t kLz77HeaderBytes = FORMATS_LZ77_HEADER_BYTES;
inline constexpr std::size_t kLz77WindowBytes = FORMATS_LZ77_WINDOW_BYTES;
inline constexpr std::uint32_t kModuleId = 0x1003U;

inline bool api_compatible(const formats_lzss_api_t* api) noexcept
{
    return api != nullptr &&
           sdk::header_compatible(api->header, FORMATS_LZSS_API_VERSION,
                                  sizeof(formats_lzss_api_t)) &&
           api->decompress_lzss != nullptr && api->compress_lzss != nullptr &&
           api->peek_lz77_size != nullptr && api->decompress_lz77 != nullptr &&
           api->compress_lz77 != nullptr;
}

struct DecodeStats
{
    std::size_t bytes_written = 0U;
    std::size_t bytes_consumed = 0U;
};

class Codec
{
  public:
    explicit Codec(const formats_lzss_api_t* api,
                   const abi_diagnostic_sink_t* diagnostics = nullptr) noexcept
        : m_api(api), m_diagnostics(diagnostics)
    {
    }

    [[nodiscard]] bool valid() const noexcept { return api_compatible(m_api); }

    [[nodiscard]] sdk::Result<DecodeStats>
    decompress_lzss(std::span<const std::uint8_t> input, std::span<std::uint8_t> output) const
    {
        if (!valid())
        {
            return fail(ABI_STATUS_INVALID_STATE, "lzss API table is incompatible",
                        __FILE__, __LINE__);
        }
        formats_lzss_decode_request_t req{};
        req.header = sdk::header_for<formats_lzss_decode_request_t>(FORMATS_LZSS_API_VERSION);
        req.input = input.data();
        req.input_size = input.size();
        req.output = output.data();
        req.output_size = output.size();
        formats_lzss_decode_result_t res{};
        const abi_status_t status = m_api->decompress_lzss(&req, &res);
        if (status != ABI_STATUS_OK)
        {
            return fail(status, "lzss decompress_lzss failed", __FILE__, __LINE__);
        }
        if (!sdk::header_compatible(res.header, FORMATS_LZSS_API_VERSION, sizeof(res)))
        {
            return fail(ABI_STATUS_INVALID_STATE, "lzss decode result header incompatible",
                        __FILE__, __LINE__);
        }
        return DecodeStats{res.bytes_written, res.bytes_consumed};
    }

    [[nodiscard]] sdk::Result<std::size_t>
    compress_lzss(std::span<const std::uint8_t> input, std::span<std::uint8_t> output) const
    {
        if (!valid())
        {
            return fail(ABI_STATUS_INVALID_STATE, "lzss API table is incompatible",
                        __FILE__, __LINE__);
        }
        formats_lzss_encode_request_t req{};
        req.header = sdk::header_for<formats_lzss_encode_request_t>(FORMATS_LZSS_API_VERSION);
        req.input = input.data();
        req.input_size = input.size();
        req.output = output.data();
        req.output_capacity = output.size();
        formats_lzss_encode_result_t res{};
        const abi_status_t status = m_api->compress_lzss(&req, &res);
        if (status != ABI_STATUS_OK)
        {
            return fail(status, "lzss compress_lzss failed", __FILE__, __LINE__);
        }
        if (!sdk::header_compatible(res.header, FORMATS_LZSS_API_VERSION, sizeof(res)))
        {
            return fail(ABI_STATUS_INVALID_STATE, "lzss encode result header incompatible",
                        __FILE__, __LINE__);
        }
        return res.bytes_written;
    }

    [[nodiscard]] sdk::Result<std::uint32_t>
    peek_lz77_size(std::span<const std::uint8_t> input) const
    {
        if (!valid())
        {
            return fail(ABI_STATUS_INVALID_STATE, "lzss API table is incompatible",
                        __FILE__, __LINE__);
        }
        formats_lzss_peek_request_t req{};
        req.header = sdk::header_for<formats_lzss_peek_request_t>(FORMATS_LZSS_API_VERSION);
        req.input = input.data();
        req.input_size = input.size();
        formats_lzss_peek_result_t res{};
        const abi_status_t status = m_api->peek_lz77_size(&req, &res);
        if (status != ABI_STATUS_OK)
        {
            return fail(status, "lzss peek_lz77_size failed", __FILE__, __LINE__);
        }
        if (!sdk::header_compatible(res.header, FORMATS_LZSS_API_VERSION, sizeof(res)))
        {
            return fail(ABI_STATUS_INVALID_STATE, "lzss peek result header incompatible",
                        __FILE__, __LINE__);
        }
        return res.decoded_size;
    }

    [[nodiscard]] sdk::Result<DecodeStats>
    decompress_lz77(std::span<const std::uint8_t> input, std::span<std::uint8_t> output) const
    {
        if (!valid())
        {
            return fail(ABI_STATUS_INVALID_STATE, "lzss API table is incompatible",
                        __FILE__, __LINE__);
        }
        formats_lzss_decode_request_t req{};
        req.header = sdk::header_for<formats_lzss_decode_request_t>(FORMATS_LZSS_API_VERSION);
        req.input = input.data();
        req.input_size = input.size();
        req.output = output.data();
        req.output_size = output.size();
        formats_lzss_decode_result_t res{};
        const abi_status_t status = m_api->decompress_lz77(&req, &res);
        if (status != ABI_STATUS_OK)
        {
            return fail(status, "lzss decompress_lz77 failed", __FILE__, __LINE__);
        }
        if (!sdk::header_compatible(res.header, FORMATS_LZSS_API_VERSION, sizeof(res)))
        {
            return fail(ABI_STATUS_INVALID_STATE, "lzss lz77 decode result header incompatible",
                        __FILE__, __LINE__);
        }
        return DecodeStats{res.bytes_written, res.bytes_consumed};
    }

    [[nodiscard]] sdk::Result<std::size_t>
    compress_lz77(std::span<const std::uint8_t> input, std::span<std::uint8_t> output) const
    {
        if (!valid())
        {
            return fail(ABI_STATUS_INVALID_STATE, "lzss API table is incompatible",
                        __FILE__, __LINE__);
        }
        formats_lzss_encode_request_t req{};
        req.header = sdk::header_for<formats_lzss_encode_request_t>(FORMATS_LZSS_API_VERSION);
        req.input = input.data();
        req.input_size = input.size();
        req.output = output.data();
        req.output_capacity = output.size();
        formats_lzss_encode_result_t res{};
        const abi_status_t status = m_api->compress_lz77(&req, &res);
        if (status != ABI_STATUS_OK)
        {
            return fail(status, "lzss compress_lz77 failed", __FILE__, __LINE__);
        }
        if (!sdk::header_compatible(res.header, FORMATS_LZSS_API_VERSION, sizeof(res)))
        {
            return fail(ABI_STATUS_INVALID_STATE, "lzss lz77 encode result header incompatible",
                        __FILE__, __LINE__);
        }
        return res.bytes_written;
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

    const formats_lzss_api_t* m_api;
    const abi_diagnostic_sink_t* m_diagnostics;
};
} // namespace formats::lzss
