#include "font_internal.hpp"

#include <cstring>

namespace
{
using namespace formats::font::internal;

abi_status_t MessageCellImpl(const formats_font_cell_request_t* request,
                             formats_font_cell_result_t* result) noexcept
{
    if (request == nullptr || result == nullptr || !header_ok(&request->header, sizeof(*request)))
    {
        return ABI_STATUS_INVALID_ARGUMENT;
    }
    const std::int32_t index =
        static_cast<std::int32_t>(request->value) - FORMATS_FONT_MESSAGE_FIRST;
    const std::int32_t u_raw =
        (index % FORMATS_FONT_MESSAGE_COLUMNS) * static_cast<std::int32_t>(FORMATS_FONT_CELL_WIDTH);
    const std::int32_t v_raw =
        (index / FORMATS_FONT_MESSAGE_COLUMNS) * static_cast<std::int32_t>(FORMATS_FONT_CELL_HEIGHT) +
        FORMATS_FONT_MESSAGE_TOP;
    *result = formats_font_cell_result_t{};
    stamp_header(&result->header, sizeof(*result));
    result->u = static_cast<std::uint8_t>(u_raw);
    result->v = static_cast<std::uint8_t>(v_raw);
    return ABI_STATUS_OK;
}

abi_status_t NumberCellImpl(const formats_font_cell_request_t* request,
                            formats_font_cell_result_t* result) noexcept
{
    if (request == nullptr || result == nullptr || !header_ok(&request->header, sizeof(*request)))
    {
        return ABI_STATUS_INVALID_ARGUMENT;
    }
    const std::int32_t index =
        static_cast<std::int32_t>(request->value) + FORMATS_FONT_NUMBER_BIAS;
    const std::int32_t u_raw = (index % FORMATS_FONT_NUMBER_COLUMNS) * FORMATS_FONT_NUMBER_PITCH;
    const std::int32_t v_raw = (index / FORMATS_FONT_NUMBER_COLUMNS) * FORMATS_FONT_NUMBER_PITCH;
    *result = formats_font_cell_result_t{};
    stamp_header(&result->header, sizeof(*result));
    result->u = static_cast<std::uint8_t>(u_raw);
    result->v = static_cast<std::uint8_t>(v_raw);
    return ABI_STATUS_OK;
}

abi_status_t UnpackGlyphImpl(const formats_font_unpack_request_t* request,
                             formats_font_unpack_result_t* result) noexcept
{
    if (request == nullptr || result == nullptr || !header_ok(&request->header, sizeof(*request)) ||
        !valid_bpp(request->bpp))
    {
        return ABI_STATUS_INVALID_ARGUMENT;
    }
    std::size_t required_src = 0U;
    if (!packed_bytes_for(request->width, request->height, request->bpp, &required_src))
    {
        return ABI_STATUS_INVALID_ARGUMENT;
    }
    const std::size_t total_pixels =
        static_cast<std::size_t>(request->width) * static_cast<std::size_t>(request->height);
    if ((required_src > 0U && request->src == nullptr) || request->src_size < required_src)
    {
        return ABI_STATUS_CORRUPT_DATA;
    }
    *result = formats_font_unpack_result_t{};
    stamp_header(&result->header, sizeof(*result));
    result->pixels_written = total_pixels;
    if (total_pixels > 0U && (request->out_indices == nullptr || request->out_capacity < total_pixels))
    {
        return ABI_STATUS_BUFFER_TOO_SMALL;
    }
    if (request->bpp == FORMATS_FONT_BPP_8)
    {
        if (total_pixels > 0U)
        {
            std::memcpy(request->out_indices, request->src, total_pixels);
        }
        return ABI_STATUS_OK;
    }
    if (request->bpp == FORMATS_FONT_BPP_4)
    {
        for (std::size_t i = 0U; i < total_pixels; ++i)
        {
            const std::uint8_t byte = request->src[i / 2U];
            request->out_indices[i] =
                ((i & 1U) == 0U) ? static_cast<std::uint8_t>(byte & kNibbleMask)
                                 : static_cast<std::uint8_t>((byte >> kNibbleShift) & kNibbleMask);
        }
        return ABI_STATUS_OK;
    }
    // 1bpp: MSB-first within each byte.
    for (std::size_t i = 0U; i < total_pixels; ++i)
    {
        const std::uint8_t byte = request->src[i / kBitsPerByte];
        const std::uint32_t shift = (kBitsPerByte - 1U) - static_cast<std::uint32_t>(i % kBitsPerByte);
        request->out_indices[i] = static_cast<std::uint8_t>((byte >> shift) & 1U);
    }
    return ABI_STATUS_OK;
}

abi_status_t ValidateSheetImpl(const formats_font_buffer_request_t* request,
                               formats_font_sheet_desc_t* result) noexcept
{
    if (request == nullptr || result == nullptr || !header_ok(&request->header, sizeof(*request)))
    {
        return ABI_STATUS_INVALID_ARGUMENT;
    }
    *result = formats_font_sheet_desc_t{};
    return validate_sheet_contents(request->data, request->data_size, result);
}

abi_status_t EncodeSheetImpl(const formats_font_encode_request_t* request,
                             formats_font_encode_result_t* result) noexcept
{
    if (request == nullptr || result == nullptr || !header_ok(&request->header, sizeof(*request)) ||
        request->desc == nullptr || !header_ok(&request->desc->header, sizeof(*request->desc)))
    {
        return ABI_STATUS_INVALID_ARGUMENT;
    }
    std::size_t required_pixels = 0U;
    if (!packed_bytes_for(request->desc->sheet_width, request->desc->sheet_height,
                          request->desc->bpp, &required_pixels) ||
        request->pixel_bytes != required_pixels || request->metric_count > kMaxUint16 ||
        request->kerning_count > kMaxUint16 ||
        (request->metric_count > 0U && request->metrics == nullptr) ||
        (request->kerning_count > 0U && request->kerning == nullptr) ||
        (request->pixel_bytes > 0U && request->pixels == nullptr))
    {
        return ABI_STATUS_INVALID_ARGUMENT;
    }
    std::size_t metrics_off = 0U;
    std::size_t kerning_off = 0U;
    std::size_t pixels_off = 0U;
    std::size_t total = 0U;
    if (!compute_sheet_layout(request->metric_count, request->kerning_count, request->pixel_bytes,
                              &metrics_off, &kerning_off, &pixels_off, &total))
    {
        return ABI_STATUS_INVALID_ARGUMENT;
    }
    *result = formats_font_encode_result_t{};
    stamp_header(&result->header, sizeof(*result));
    result->bytes_written = total;
    if (request->out_data == nullptr || request->out_capacity < total)
    {
        return ABI_STATUS_BUFFER_TOO_SMALL;
    }
    for (std::size_t i = 0U; i < request->metric_count; ++i)
    {
        const auto& m = request->metrics[i];
        const std::uint32_t right = static_cast<std::uint32_t>(m.box_x) + m.box_w;
        const std::uint32_t bottom = static_cast<std::uint32_t>(m.box_y) + m.box_h;
        if (!header_ok(&m.header, sizeof(m)) || right > request->desc->sheet_width ||
            bottom > request->desc->sheet_height)
        {
            return ABI_STATUS_INVALID_ARGUMENT;
        }
    }
    for (std::size_t i = 0U; i < request->kerning_count; ++i)
    {
        if (!header_ok(&request->kerning[i].header, sizeof(formats_font_kerning_pair_t)))
        {
            return ABI_STATUS_INVALID_ARGUMENT;
        }
    }
    std::uint8_t* out = request->out_data;
    write_le32(out + 0U, FORMATS_FONT_MAGIC);
    write_le16(out + 4U, FORMATS_FONT_FORMAT_VERSION);
    write_le16(out + 6U, request->desc->bpp);
    write_le16(out + 8U, request->desc->sheet_width);
    write_le16(out + 10U, request->desc->sheet_height);
    write_le16(out + 12U, request->desc->glyph_width);
    write_le16(out + 14U, request->desc->glyph_height);
    write_le16(out + 16U, static_cast<std::uint16_t>(request->metric_count));
    write_le16(out + 18U, static_cast<std::uint16_t>(request->kerning_count));
    write_le32(out + 20U, static_cast<std::uint32_t>(request->pixel_bytes));
    for (std::size_t i = 0U; i < request->metric_count; ++i)
    {
        write_metric(out + metrics_off + (i * FORMATS_FONT_METRIC_RECORD_BYTES), request->metrics[i]);
    }
    for (std::size_t i = 0U; i < request->kerning_count; ++i)
    {
        write_kerning(out + kerning_off + (i * FORMATS_FONT_KERNING_RECORD_BYTES),
                      request->kerning[i]);
    }
    if (request->pixel_bytes > 0U)
    {
        std::memcpy(out + pixels_off, request->pixels, request->pixel_bytes);
    }
    return ABI_STATUS_OK;
}

abi_status_t DecodeSheetImpl(const formats_font_decode_request_t* request,
                             formats_font_decode_result_t* result) noexcept
{
    if (request == nullptr || result == nullptr || !header_ok(&request->header, sizeof(*request)))
    {
        return ABI_STATUS_INVALID_ARGUMENT;
    }
    *result = formats_font_decode_result_t{};
    stamp_header(&result->header, sizeof(*result));
    const abi_status_t status =
        validate_sheet_contents(request->data, request->data_size, &result->desc);
    if (status != ABI_STATUS_OK)
    {
        return status;
    }
    result->metrics_written = result->desc.metric_count;
    result->kerning_written = result->desc.kerning_count;
    result->pixel_bytes_written = result->desc.pixel_data_bytes;
    if ((result->desc.metric_count > 0U &&
         (request->out_metrics == nullptr || request->metric_capacity < result->desc.metric_count)) ||
        (result->desc.kerning_count > 0U &&
         (request->out_kerning == nullptr ||
          request->kerning_capacity < result->desc.kerning_count)) ||
        (result->desc.pixel_data_bytes > 0U &&
         (request->out_pixels == nullptr ||
          request->pixel_capacity < result->desc.pixel_data_bytes)))
    {
        return ABI_STATUS_BUFFER_TOO_SMALL;
    }
    std::size_t metrics_off = 0U;
    std::size_t kerning_off = 0U;
    std::size_t pixels_off = 0U;
    (void)parse_header(request->data, request->data_size, nullptr, &metrics_off, &kerning_off,
                       &pixels_off);
    for (std::size_t i = 0U; i < result->desc.metric_count; ++i)
    {
        read_metric(request->data + metrics_off + (i * FORMATS_FONT_METRIC_RECORD_BYTES),
                    &request->out_metrics[i]);
    }
    for (std::size_t i = 0U; i < result->desc.kerning_count; ++i)
    {
        read_kerning(request->data + kerning_off + (i * FORMATS_FONT_KERNING_RECORD_BYTES),
                     &request->out_kerning[i]);
    }
    if (result->desc.pixel_data_bytes > 0U)
    {
        std::memcpy(request->out_pixels, request->data + pixels_off, result->desc.pixel_data_bytes);
    }
    return ABI_STATUS_OK;
}

constexpr formats_font_api_t kApi = {
    .header = {.abi_version = FORMATS_FONT_API_VERSION,
               .struct_size = static_cast<std::uint32_t>(sizeof(formats_font_api_t))},
    .message_cell = &MessageCellImpl,
    .number_cell = &NumberCellImpl,
    .unpack_glyph = &UnpackGlyphImpl,
    .validate_sheet = &ValidateSheetImpl,
    .encode_sheet = &EncodeSheetImpl,
    .decode_sheet = &DecodeSheetImpl,
};
} // namespace

extern "C" FORMATS_FONT_PUBLIC const formats_font_api_t* formats_font_api(void)
{
    return &kApi;
}
