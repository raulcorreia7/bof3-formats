#pragma once

#include "formats/tim/abi.h"
#include "sdk/abi.hpp"

#include <cstdint>
#include <span>
#include <string_view>

namespace formats::tim
{
inline constexpr std::uint32_t kMagic = FORMATS_TIM_MAGIC;
inline constexpr std::size_t kHeaderBytes = FORMATS_TIM_HEADER_BYTES;
inline constexpr std::size_t kBlockHeaderBytes = FORMATS_TIM_BLOCK_HEADER_BYTES;
inline constexpr std::uint32_t kMode4Bpp = FORMATS_TIM_MODE_4BPP;
inline constexpr std::uint32_t kMode8Bpp = FORMATS_TIM_MODE_8BPP;
inline constexpr std::uint32_t kMode16Bpp = FORMATS_TIM_MODE_16BPP;
inline constexpr std::uint32_t kMode24Bpp = FORMATS_TIM_MODE_24BPP;
inline constexpr std::uint32_t kColorExpand = FORMATS_TIM_COLOR_EXPAND;
inline constexpr std::uint32_t kColorShift = FORMATS_TIM_COLOR_SHIFT;
inline constexpr std::uint32_t kModuleId = 0x1004U;

inline bool api_compatible(const formats_tim_api_t* api) noexcept
{
    return api != nullptr &&
           sdk::header_compatible(api->header, FORMATS_TIM_API_VERSION,
                                  sizeof(formats_tim_api_t)) &&
           api->inspect != nullptr && api->decode_rgba != nullptr &&
           api->encode != nullptr && api->rgb555_to_rgba8888 != nullptr &&
           api->rgba8888_to_rgb555 != nullptr;
}

struct ImageInfo
{
    std::uint32_t mode = 0U;
    bool has_clut = false;
    std::uint32_t pixel_width = 0U;
    std::uint32_t pixel_height = 0U;
    formats_tim_block_info_t clut{};
    formats_tim_block_info_t image{};
};

struct DecodeInfo
{
    std::uint32_t pixel_width = 0U;
    std::uint32_t pixel_height = 0U;
    std::size_t bytes_written = 0U;
};

class Codec
{
  public:
    explicit Codec(const formats_tim_api_t* api,
                   const abi_diagnostic_sink_t* diagnostics = nullptr) noexcept
        : m_api(api), m_diagnostics(diagnostics)
    {
    }

    [[nodiscard]] bool valid() const noexcept { return api_compatible(m_api); }

    [[nodiscard]] sdk::Result<ImageInfo> inspect(std::span<const std::uint8_t> data) const
    {
        if (!valid())
        {
            return fail(ABI_STATUS_INVALID_STATE, "tim API table is incompatible",
                        __FILE__, __LINE__);
        }
        formats_tim_inspect_request_t req{};
        req.header = sdk::header_for<formats_tim_inspect_request_t>(FORMATS_TIM_API_VERSION);
        req.data = data.data();
        req.size = data.size();
        formats_tim_inspect_result_t res{};
        const abi_status_t status = m_api->inspect(&req, &res);
        if (status != ABI_STATUS_OK)
        {
            return fail(status, "tim inspect failed", __FILE__, __LINE__);
        }
        if (!sdk::header_compatible(res.header, FORMATS_TIM_API_VERSION, sizeof(res)))
        {
            return fail(ABI_STATUS_INVALID_STATE, "tim inspect result header incompatible",
                        __FILE__, __LINE__);
        }
        return ImageInfo{res.mode, res.has_clut != 0U, res.pixel_width, res.pixel_height,
                         res.clut, res.image};
    }

    [[nodiscard]] sdk::Result<DecodeInfo> decode_rgba(std::span<const std::uint8_t> data,
                                                      std::span<std::uint8_t> out_rgba,
                                                      std::uint32_t clut_row = 0U,
                                                      std::uint32_t color_mode = kColorExpand,
                                                      bool zero_is_transparent = true) const
    {
        if (!valid())
        {
            return fail(ABI_STATUS_INVALID_STATE, "tim API table is incompatible",
                        __FILE__, __LINE__);
        }
        formats_tim_decode_request_t req{};
        req.header = sdk::header_for<formats_tim_decode_request_t>(FORMATS_TIM_API_VERSION);
        req.data = data.data();
        req.size = data.size();
        req.clut_row = clut_row;
        req.color_mode = color_mode;
        req.zero_is_transparent = zero_is_transparent ? 1U : 0U;
        req.out_rgba = out_rgba.data();
        req.out_capacity = out_rgba.size();
        formats_tim_decode_result_t res{};
        const abi_status_t status = m_api->decode_rgba(&req, &res);
        if (status != ABI_STATUS_OK)
        {
            return fail(status, "tim decode_rgba failed", __FILE__, __LINE__);
        }
        if (!sdk::header_compatible(res.header, FORMATS_TIM_API_VERSION, sizeof(res)))
        {
            return fail(ABI_STATUS_INVALID_STATE, "tim decode result header incompatible",
                        __FILE__, __LINE__);
        }
        return DecodeInfo{res.pixel_width, res.pixel_height, res.bytes_written};
    }

    [[nodiscard]] sdk::Result<std::size_t> encode(const formats_tim_encode_request_t& input,
                                                  std::span<std::uint8_t> out_data) const
    {
        if (!valid())
        {
            return fail(ABI_STATUS_INVALID_STATE, "tim API table is incompatible",
                        __FILE__, __LINE__);
        }
        formats_tim_encode_request_t req = input;
        req.header = sdk::header_for<formats_tim_encode_request_t>(FORMATS_TIM_API_VERSION);
        req.out_data = out_data.data();
        req.out_capacity = out_data.size();
        formats_tim_encode_result_t res{};
        const abi_status_t status = m_api->encode(&req, &res);
        if (status != ABI_STATUS_OK)
        {
            return fail(status, "tim encode failed", __FILE__, __LINE__);
        }
        if (!sdk::header_compatible(res.header, FORMATS_TIM_API_VERSION, sizeof(res)))
        {
            return fail(ABI_STATUS_INVALID_STATE, "tim encode result header incompatible",
                        __FILE__, __LINE__);
        }
        return res.bytes_written;
    }

    [[nodiscard]] sdk::Result<std::size_t>
    rgb555_to_rgba8888(std::span<const std::uint16_t> src, std::span<std::uint8_t> out_rgba,
                       std::uint32_t color_mode = kColorExpand,
                       bool zero_is_transparent = true) const
    {
        if (!valid())
        {
            return fail(ABI_STATUS_INVALID_STATE, "tim API table is incompatible",
                        __FILE__, __LINE__);
        }
        formats_tim_rgb555_to_rgba_request_t req{};
        req.header =
            sdk::header_for<formats_tim_rgb555_to_rgba_request_t>(FORMATS_TIM_API_VERSION);
        req.src_rgb555 = src.data();
        req.pixel_count = src.size();
        req.color_mode = color_mode;
        req.zero_is_transparent = zero_is_transparent ? 1U : 0U;
        req.out_rgba = out_rgba.data();
        req.out_capacity = out_rgba.size();
        formats_tim_convert_result_t res{};
        const abi_status_t status = m_api->rgb555_to_rgba8888(&req, &res);
        if (status != ABI_STATUS_OK)
        {
            return fail(status, "tim rgb555_to_rgba8888 failed", __FILE__, __LINE__);
        }
        if (!sdk::header_compatible(res.header, FORMATS_TIM_API_VERSION, sizeof(res)))
        {
            return fail(ABI_STATUS_INVALID_STATE, "tim convert result header incompatible",
                        __FILE__, __LINE__);
        }
        return res.pixels_written;
    }

    [[nodiscard]] sdk::Result<std::size_t>
    rgba8888_to_rgb555(std::span<const std::uint8_t> src_rgba, std::span<std::uint16_t> out_words,
                       std::uint8_t alpha_threshold = 128U, bool stp_for_semi = false) const
    {
        if (!valid())
        {
            return fail(ABI_STATUS_INVALID_STATE, "tim API table is incompatible",
                        __FILE__, __LINE__);
        }
        formats_tim_rgba_to_rgb555_request_t req{};
        req.header =
            sdk::header_for<formats_tim_rgba_to_rgb555_request_t>(FORMATS_TIM_API_VERSION);
        req.src_rgba = src_rgba.data();
        req.pixel_count = src_rgba.size() / 4U;
        req.alpha_threshold = alpha_threshold;
        req.stp_for_semi = stp_for_semi ? 1U : 0U;
        req.out_rgb555 = out_words.data();
        req.out_capacity_words = out_words.size();
        formats_tim_convert_result_t res{};
        const abi_status_t status = m_api->rgba8888_to_rgb555(&req, &res);
        if (status != ABI_STATUS_OK)
        {
            return fail(status, "tim rgba8888_to_rgb555 failed", __FILE__, __LINE__);
        }
        if (!sdk::header_compatible(res.header, FORMATS_TIM_API_VERSION, sizeof(res)))
        {
            return fail(ABI_STATUS_INVALID_STATE, "tim convert result header incompatible",
                        __FILE__, __LINE__);
        }
        return res.pixels_written;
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

    const formats_tim_api_t* m_api;
    const abi_diagnostic_sink_t* m_diagnostics;
};
} // namespace formats::tim
