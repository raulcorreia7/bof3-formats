#pragma once

#include "formats/font/abi.h"
#include "sdk/abi.hpp"

#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>
#include <vector>

namespace formats::font
{
inline constexpr std::uint32_t kModuleId = 0x1008U;
inline constexpr std::uint32_t kMagic = FORMATS_FONT_MAGIC;
inline constexpr std::uint16_t kFormatVersion = FORMATS_FONT_FORMAT_VERSION;
inline constexpr std::size_t kHeaderBytes = FORMATS_FONT_HEADER_BYTES;
inline constexpr std::size_t kMetricRecordBytes = FORMATS_FONT_METRIC_RECORD_BYTES;
inline constexpr std::size_t kKerningRecordBytes = FORMATS_FONT_KERNING_RECORD_BYTES;
inline constexpr std::size_t kCellWidth = FORMATS_FONT_CELL_WIDTH;
inline constexpr std::size_t kCellHeight = FORMATS_FONT_CELL_HEIGHT;

inline bool api_compatible(const formats_font_api_t* api) noexcept
{
    return api != nullptr &&
           sdk::header_compatible(api->header, FORMATS_FONT_API_VERSION,
                                  sizeof(formats_font_api_t)) &&
           api->message_cell != nullptr && api->number_cell != nullptr &&
           api->unpack_glyph != nullptr && api->validate_sheet != nullptr &&
           api->encode_sheet != nullptr && api->decode_sheet != nullptr;
}

struct CellCoord
{
    std::uint16_t u = 0U, v = 0U;
};

struct SheetDesc
{
    std::uint16_t bpp = FORMATS_FONT_BPP_4;
    std::uint16_t sheet_width = 0U, sheet_height = 0U;
    std::uint16_t glyph_width = 0U, glyph_height = 0U;
    std::uint16_t metric_count = 0U, kerning_count = 0U;
    std::uint32_t pixel_data_bytes = 0U;
};

struct GlyphMetric
{
    std::uint32_t codepoint = 0U;
    std::uint16_t box_x = 0U, box_y = 0U, box_w = 0U, box_h = 0U;
    std::int16_t bearing_x = 0, bearing_y = 0;
    std::uint16_t advance_x = 0U;
};

struct KerningPair
{
    std::uint32_t left_codepoint = 0U, right_codepoint = 0U;
    std::int16_t offset_x = 0;
};

struct Sheet
{
    SheetDesc desc{};
    std::vector<GlyphMetric> metrics;
    std::vector<KerningPair> kerning;
    std::vector<std::uint8_t> pixels;
};

class Codec
{
  public:
    explicit Codec(const formats_font_api_t* api,
                   const abi_diagnostic_sink_t* diagnostics = nullptr) noexcept
        : m_api(api), m_diagnostics(diagnostics)
    {
    }

    [[nodiscard]] bool valid() const noexcept { return api_compatible(m_api); }

    [[nodiscard]] sdk::Result<CellCoord> message_cell(std::uint8_t byte) const
    {
        if (!valid())
        {
            return fail(ABI_STATUS_INVALID_STATE, "font API table is incompatible", __FILE__, __LINE__);
        }
        formats_font_cell_request_t req{
            sdk::header_for<formats_font_cell_request_t>(FORMATS_FONT_API_VERSION), byte, {0, 0, 0}};
        formats_font_cell_result_t res{};
        const abi_status_t status = m_api->message_cell(&req, &res);
        if (status != ABI_STATUS_OK)
        {
            return fail(status, "font message_cell failed", __FILE__, __LINE__);
        }
        return CellCoord{res.u, res.v};
    }

    [[nodiscard]] sdk::Result<CellCoord> number_cell(std::uint8_t number) const
    {
        if (!valid())
        {
            return fail(ABI_STATUS_INVALID_STATE, "font API table is incompatible", __FILE__, __LINE__);
        }
        formats_font_cell_request_t req{
            sdk::header_for<formats_font_cell_request_t>(FORMATS_FONT_API_VERSION), number, {0, 0, 0}};
        formats_font_cell_result_t res{};
        const abi_status_t status = m_api->number_cell(&req, &res);
        if (status != ABI_STATUS_OK)
        {
            return fail(status, "font number_cell failed", __FILE__, __LINE__);
        }
        return CellCoord{res.u, res.v};
    }

    [[nodiscard]] sdk::Result<std::size_t> unpack_glyph(std::uint32_t width, std::uint32_t height,
                                                        std::uint32_t bpp,
                                                        std::span<const std::uint8_t> src,
                                                        std::span<std::uint8_t> out_indices) const
    {
        if (!valid())
        {
            return fail(ABI_STATUS_INVALID_STATE, "font API table is incompatible", __FILE__, __LINE__);
        }
        formats_font_unpack_request_t req{
            sdk::header_for<formats_font_unpack_request_t>(FORMATS_FONT_API_VERSION),
            width, height, bpp, 0U, src.data(), src.size(), out_indices.data(), out_indices.size()};
        formats_font_unpack_result_t res{};
        const abi_status_t status = m_api->unpack_glyph(&req, &res);
        if (status != ABI_STATUS_OK)
        {
            return fail(status, "font unpack_glyph failed", __FILE__, __LINE__);
        }
        return res.pixels_written;
    }

    [[nodiscard]] sdk::Result<SheetDesc> validate_sheet(std::span<const std::uint8_t> data) const
    {
        if (!valid())
        {
            return fail(ABI_STATUS_INVALID_STATE, "font API table is incompatible", __FILE__, __LINE__);
        }
        formats_font_buffer_request_t req{
            sdk::header_for<formats_font_buffer_request_t>(FORMATS_FONT_API_VERSION),
            data.data(), data.size()};
        formats_font_sheet_desc_t out{};
        const abi_status_t status = m_api->validate_sheet(&req, &out);
        if (status != ABI_STATUS_OK)
        {
            return fail(status, "font validate_sheet failed", __FILE__, __LINE__);
        }
        return from_c_desc(out);
    }

    [[nodiscard]] sdk::Result<std::size_t> encode_sheet(const Sheet& sheet,
                                                        std::span<std::uint8_t> out_buffer) const
    {
        if (!valid())
        {
            return fail(ABI_STATUS_INVALID_STATE, "font API table is incompatible", __FILE__, __LINE__);
        }
        formats_font_sheet_desc_t desc{
            sdk::header_for<formats_font_sheet_desc_t>(FORMATS_FONT_API_VERSION),
            sheet.desc.bpp, sheet.desc.sheet_width, sheet.desc.sheet_height,
            sheet.desc.glyph_width, sheet.desc.glyph_height,
            static_cast<std::uint16_t>(sheet.metrics.size()),
            static_cast<std::uint16_t>(sheet.kerning.size()), 0U,
            static_cast<std::uint32_t>(sheet.pixels.size())};
        std::vector<formats_font_glyph_metric_t> c_metrics;
        c_metrics.reserve(sheet.metrics.size());
        for (const auto& m : sheet.metrics)
        {
            c_metrics.push_back(
                {sdk::header_for<formats_font_glyph_metric_t>(FORMATS_FONT_API_VERSION),
                 m.codepoint, m.box_x, m.box_y, m.box_w, m.box_h,
                 m.bearing_x, m.bearing_y, m.advance_x, 0U});
        }
        std::vector<formats_font_kerning_pair_t> c_kerning;
        c_kerning.reserve(sheet.kerning.size());
        for (const auto& k : sheet.kerning)
        {
            c_kerning.push_back(
                {sdk::header_for<formats_font_kerning_pair_t>(FORMATS_FONT_API_VERSION),
                 k.left_codepoint, k.right_codepoint, k.offset_x, 0U});
        }
        formats_font_encode_request_t req{
            sdk::header_for<formats_font_encode_request_t>(FORMATS_FONT_API_VERSION),
            &desc, c_metrics.data(), c_metrics.size(), c_kerning.data(), c_kerning.size(),
            sheet.pixels.data(), sheet.pixels.size(), out_buffer.data(), out_buffer.size()};
        formats_font_encode_result_t res{};
        const abi_status_t status = m_api->encode_sheet(&req, &res);
        if (status != ABI_STATUS_OK)
        {
            return fail(status, "font encode_sheet failed", __FILE__, __LINE__);
        }
        return res.bytes_written;
    }

    [[nodiscard]] sdk::Result<Sheet> decode_sheet(std::span<const std::uint8_t> data) const
    {
        auto desc = validate_sheet(data);
        if (!desc.has_value())
        {
            return std::unexpected(desc.error());
        }
        std::vector<formats_font_glyph_metric_t> c_metrics(desc->metric_count);
        std::vector<formats_font_kerning_pair_t> c_kerning(desc->kerning_count);
        std::vector<std::uint8_t> pixels(desc->pixel_data_bytes);
        formats_font_decode_request_t req{
            sdk::header_for<formats_font_decode_request_t>(FORMATS_FONT_API_VERSION),
            data.data(), data.size(), c_metrics.data(), c_metrics.size(),
            c_kerning.data(), c_kerning.size(), pixels.data(), pixels.size()};
        formats_font_decode_result_t res{};
        const abi_status_t status = m_api->decode_sheet(&req, &res);
        if (status != ABI_STATUS_OK)
        {
            return fail(status, "font decode_sheet failed", __FILE__, __LINE__);
        }
        Sheet out{};
        out.desc = from_c_desc(res.desc);
        out.metrics.reserve(res.metrics_written);
        for (std::size_t i = 0U; i < res.metrics_written; ++i)
        {
            const auto& m = c_metrics[i];
            out.metrics.push_back(
                {m.codepoint, m.box_x, m.box_y, m.box_w, m.box_h, m.bearing_x, m.bearing_y, m.advance_x});
        }
        out.kerning.reserve(res.kerning_written);
        for (std::size_t i = 0U; i < res.kerning_written; ++i)
        {
            const auto& k = c_kerning[i];
            out.kerning.push_back({k.left_codepoint, k.right_codepoint, k.offset_x});
        }
        out.pixels = std::move(pixels);
        return out;
    }

  private:
    static SheetDesc from_c_desc(const formats_font_sheet_desc_t& d) noexcept
    {
        return {d.bpp, d.sheet_width, d.sheet_height, d.glyph_width, d.glyph_height,
                d.metric_count, d.kerning_count, d.pixel_data_bytes};
    }

    [[nodiscard]] std::unexpected<sdk::Error> fail(abi_status_t status, std::string_view message,
                                                   const char* file,
                                                   std::uint32_t line) const noexcept
    {
        sdk::emit_diagnostic(m_diagnostics, ABI_SEVERITY_ERROR, status, kModuleId, message, 0, file,
                             line);
        return std::unexpected(sdk::Error{status, sdk::status_text(status)});
    }

    const formats_font_api_t* m_api;
    const abi_diagnostic_sink_t* m_diagnostics;
};
} // namespace formats::font
