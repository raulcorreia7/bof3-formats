#include "font_internal.hpp"

#include <limits>

namespace formats::font::internal
{
namespace
{
bool mul_overflow(std::size_t a, std::size_t b, std::size_t* out) noexcept
{
    if (b != 0U && a > (std::numeric_limits<std::size_t>::max() / b))
    {
        return true;
    }
    *out = a * b;
    return false;
}

bool add_overflow(std::size_t a, std::size_t b, std::size_t* out) noexcept
{
    if (a > (std::numeric_limits<std::size_t>::max() - b))
    {
        return true;
    }
    *out = a + b;
    return false;
}
} // namespace

bool packed_bytes_for(std::size_t width, std::size_t height, std::uint32_t bpp,
                      std::size_t* out_bytes) noexcept
{
    if (!valid_bpp(bpp))
    {
        return false;
    }
    std::size_t pixels = 0U;
    std::size_t bits = 0U;
    if (mul_overflow(width, height, &pixels) || mul_overflow(pixels, bpp, &bits))
    {
        return false;
    }
    *out_bytes = (bits + (kBitsPerByte - 1U)) / kBitsPerByte;
    return true;
}

bool compute_sheet_layout(std::size_t metric_count, std::size_t kerning_count,
                          std::size_t pixel_bytes, std::size_t* metrics_offset,
                          std::size_t* kerning_offset, std::size_t* pixels_offset,
                          std::size_t* total_bytes) noexcept
{
    std::size_t metrics_bytes = 0U;
    std::size_t kerning_bytes = 0U;
    std::size_t kerning_off = 0U;
    std::size_t pixels_off = 0U;
    std::size_t total = 0U;
    if (mul_overflow(metric_count, FORMATS_FONT_METRIC_RECORD_BYTES, &metrics_bytes) ||
        mul_overflow(kerning_count, FORMATS_FONT_KERNING_RECORD_BYTES, &kerning_bytes) ||
        add_overflow(FORMATS_FONT_HEADER_BYTES, metrics_bytes, &kerning_off) ||
        add_overflow(kerning_off, kerning_bytes, &pixels_off) ||
        add_overflow(pixels_off, pixel_bytes, &total))
    {
        return false;
    }
    if (metrics_offset != nullptr)
    {
        *metrics_offset = FORMATS_FONT_HEADER_BYTES;
    }
    if (kerning_offset != nullptr)
    {
        *kerning_offset = kerning_off;
    }
    if (pixels_offset != nullptr)
    {
        *pixels_offset = pixels_off;
    }
    if (total_bytes != nullptr)
    {
        *total_bytes = total;
    }
    return true;
}

abi_status_t parse_header(const std::uint8_t* data, std::size_t data_size,
                          formats_font_sheet_desc_t* out_desc, std::size_t* metrics_offset,
                          std::size_t* kerning_offset, std::size_t* pixels_offset) noexcept
{
    if (data == nullptr || data_size < FORMATS_FONT_HEADER_BYTES)
    {
        return ABI_STATUS_CORRUPT_DATA;
    }
    if (read_le32(data + 0U) != FORMATS_FONT_MAGIC)
    {
        return ABI_STATUS_CORRUPT_DATA;
    }
    if (read_le16(data + 4U) != FORMATS_FONT_FORMAT_VERSION)
    {
        return ABI_STATUS_UNSUPPORTED;
    }
    formats_font_sheet_desc_t desc{};
    stamp_header(&desc.header, sizeof(desc));
    desc.bpp = read_le16(data + 6U);
    desc.sheet_width = read_le16(data + 8U);
    desc.sheet_height = read_le16(data + 10U);
    desc.glyph_width = read_le16(data + 12U);
    desc.glyph_height = read_le16(data + 14U);
    desc.metric_count = read_le16(data + 16U);
    desc.kerning_count = read_le16(data + 18U);
    desc.pixel_data_bytes = read_le32(data + 20U);

    std::size_t required_pixels = 0U;
    std::size_t total = 0U;
    if (!packed_bytes_for(desc.sheet_width, desc.sheet_height, desc.bpp, &required_pixels) ||
        desc.pixel_data_bytes != required_pixels ||
        !compute_sheet_layout(desc.metric_count, desc.kerning_count, desc.pixel_data_bytes,
                              metrics_offset, kerning_offset, pixels_offset, &total) ||
        total != data_size)
    {
        return ABI_STATUS_CORRUPT_DATA;
    }
    if (out_desc != nullptr)
    {
        *out_desc = desc;
    }
    return ABI_STATUS_OK;
}

void read_metric(const std::uint8_t* src, formats_font_glyph_metric_t* out) noexcept
{
    *out = formats_font_glyph_metric_t{};
    stamp_header(&out->header, sizeof(*out));
    out->codepoint = read_le32(src + 0U);
    out->box_x = read_le16(src + 4U);
    out->box_y = read_le16(src + 6U);
    out->box_w = read_le16(src + 8U);
    out->box_h = read_le16(src + 10U);
    out->bearing_x = read_le_i16(src + 12U);
    out->bearing_y = read_le_i16(src + 14U);
    out->advance_x = read_le16(src + 16U);
    out->reserved = read_le16(src + 18U);
}

void write_metric(std::uint8_t* dst, const formats_font_glyph_metric_t& src) noexcept
{
    write_le32(dst + 0U, src.codepoint);
    write_le16(dst + 4U, src.box_x);
    write_le16(dst + 6U, src.box_y);
    write_le16(dst + 8U, src.box_w);
    write_le16(dst + 10U, src.box_h);
    write_le_i16(dst + 12U, src.bearing_x);
    write_le_i16(dst + 14U, src.bearing_y);
    write_le16(dst + 16U, src.advance_x);
    write_le16(dst + 18U, src.reserved);
}

void read_kerning(const std::uint8_t* src, formats_font_kerning_pair_t* out) noexcept
{
    *out = formats_font_kerning_pair_t{};
    stamp_header(&out->header, sizeof(*out));
    out->left_codepoint = read_le32(src + 0U);
    out->right_codepoint = read_le32(src + 4U);
    out->offset_x = read_le_i16(src + 8U);
    out->reserved = read_le16(src + 10U);
}

void write_kerning(std::uint8_t* dst, const formats_font_kerning_pair_t& src) noexcept
{
    write_le32(dst + 0U, src.left_codepoint);
    write_le32(dst + 4U, src.right_codepoint);
    write_le_i16(dst + 8U, src.offset_x);
    write_le16(dst + 10U, src.reserved);
}

abi_status_t validate_sheet_contents(const std::uint8_t* data, std::size_t data_size,
                                     formats_font_sheet_desc_t* out_desc) noexcept
{
    formats_font_sheet_desc_t desc{};
    std::size_t metrics_off = 0U;
    const abi_status_t status =
        parse_header(data, data_size, &desc, &metrics_off, nullptr, nullptr);
    if (status != ABI_STATUS_OK)
    {
        return status;
    }
    for (std::size_t i = 0U; i < desc.metric_count; ++i)
    {
        formats_font_glyph_metric_t m{};
        read_metric(data + metrics_off + (i * FORMATS_FONT_METRIC_RECORD_BYTES), &m);
        const std::uint32_t right = static_cast<std::uint32_t>(m.box_x) + m.box_w;
        const std::uint32_t bottom = static_cast<std::uint32_t>(m.box_y) + m.box_h;
        if (right > desc.sheet_width || bottom > desc.sheet_height)
        {
            return ABI_STATUS_CORRUPT_DATA;
        }
    }
    if (out_desc != nullptr)
    {
        *out_desc = desc;
    }
    return ABI_STATUS_OK;
}
} // namespace formats::font::internal
