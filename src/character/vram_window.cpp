#include "character_internal.hpp"

namespace formats::character::detail
{
abi_status_t LookupAnim(const std::uint8_t* data, std::size_t size, std::uint32_t anim_id,
                        formats_character_anim_result_t* out) noexcept
{
    formats_character_bundle_desc_t desc{};
    const abi_status_t status = ParseBundleHeader(data, size, &desc);
    if (status != ABI_STATUS_OK)
    {
        return status;
    }
    const std::size_t anim_offset =
        FORMATS_CHARACTER_HEADER_BYTES +
        (static_cast<std::size_t>(desc.vram_rect_count) * FORMATS_CHARACTER_VRAM_RECT_BYTES) +
        (static_cast<std::size_t>(desc.clut_count) * FORMATS_CHARACTER_CLUT_ENTRY_BYTES);
    const std::uint8_t* p = data + anim_offset;
    for (std::size_t i = 0U; i < desc.anim_count; ++i)
    {
        const std::uint32_t id = ReadLe32(p);
        if (id == anim_id)
        {
            *out = formats_character_anim_result_t{};
            out->header.abi_version = FORMATS_CHARACTER_API_VERSION;
            out->header.struct_size = static_cast<std::uint32_t>(sizeof(*out));
            out->array_index = static_cast<std::uint32_t>(i);
            out->anim.header.abi_version = FORMATS_CHARACTER_API_VERSION;
            out->anim.header.struct_size = static_cast<std::uint32_t>(sizeof(out->anim));
            out->anim.anim_id = id;
            out->anim.first_frame_index = ReadLe16(p + 4U);
            out->anim.frame_count = ReadLe16(p + 6U);
            out->anim.ticks_per_frame = ReadLe16(p + 8U);
            out->anim.flags = ReadLe16(p + 10U);
            return ABI_STATUS_OK;
        }
        p += FORMATS_CHARACTER_ANIM_ENTRY_BYTES;
    }
    return ABI_STATUS_NOT_FOUND;
}

abi_status_t LookupFrame(const std::uint8_t* data, std::size_t size, std::uint32_t frame_id,
                         formats_character_frame_result_t* out) noexcept
{
    formats_character_bundle_desc_t desc{};
    const abi_status_t status = ParseBundleHeader(data, size, &desc);
    if (status != ABI_STATUS_OK)
    {
        return status;
    }
    const std::size_t frame_offset =
        FORMATS_CHARACTER_HEADER_BYTES +
        (static_cast<std::size_t>(desc.vram_rect_count) * FORMATS_CHARACTER_VRAM_RECT_BYTES) +
        (static_cast<std::size_t>(desc.clut_count) * FORMATS_CHARACTER_CLUT_ENTRY_BYTES) +
        (static_cast<std::size_t>(desc.anim_count) * FORMATS_CHARACTER_ANIM_ENTRY_BYTES);
    const std::uint8_t* p = data + frame_offset;
    for (std::size_t i = 0U; i < desc.frame_count; ++i)
    {
        const std::uint32_t id = ReadLe32(p);
        if (id == frame_id)
        {
            *out = formats_character_frame_result_t{};
            out->header.abi_version = FORMATS_CHARACTER_API_VERSION;
            out->header.struct_size = static_cast<std::uint32_t>(sizeof(*out));
            out->array_index = static_cast<std::uint32_t>(i);
            out->frame.header.abi_version = FORMATS_CHARACTER_API_VERSION;
            out->frame.header.struct_size = static_cast<std::uint32_t>(sizeof(out->frame));
            out->frame.frame_id = id;
            out->frame.vram_rect_index = ReadLe16(p + 4U);
            out->frame.clut_index = ReadLe16(p + 6U);
            out->frame.u = p[8];
            out->frame.v = p[9];
            out->frame.width = p[10];
            out->frame.height = p[11];
            out->frame.origin_x = static_cast<std::int16_t>(ReadLe16(p + 12U));
            out->frame.origin_y = static_cast<std::int16_t>(ReadLe16(p + 14U));
            return ABI_STATUS_OK;
        }
        p += FORMATS_CHARACTER_FRAME_BYTES;
    }
    return ABI_STATUS_NOT_FOUND;
}

abi_status_t ComputeVramCoords(const formats_character_vram_query_t* q,
                               formats_character_vram_coords_t* out) noexcept
{
    if (q == nullptr || out == nullptr || q->blend_mode > kMaxBlendMode)
    {
        return ABI_STATUS_INVALID_ARGUMENT;
    }
    std::uint16_t color_mode = 0U;
    std::uint16_t texels_per_word = 1U;
    if (q->bpp == kBpp4)
    {
        color_mode = 0U;
        texels_per_word = 4U;
    }
    else if (q->bpp == kBpp8)
    {
        color_mode = 1U;
        texels_per_word = 2U;
    }
    else if (q->bpp == kBpp16)
    {
        color_mode = 2U;
        texels_per_word = 1U;
    }
    else
    {
        return ABI_STATUS_INVALID_ARGUMENT;
    }

    const bool in_bounds =
        q->x < FORMATS_CHARACTER_VRAM_WIDTH && q->y < FORMATS_CHARACTER_VRAM_HEIGHT;
    const std::uint16_t page_col = static_cast<std::uint16_t>(q->x / FORMATS_CHARACTER_TPAGE_COL_WORDS);
    const std::uint16_t page_row = static_cast<std::uint16_t>(q->y / FORMATS_CHARACTER_TPAGE_ROW_ROWS);
    const std::uint16_t local_words_x =
        static_cast<std::uint16_t>(q->x % FORMATS_CHARACTER_TPAGE_COL_WORDS);
    const std::uint16_t local_y =
        static_cast<std::uint16_t>(q->y % FORMATS_CHARACTER_TPAGE_ROW_ROWS);
    const std::uint16_t row_bit = page_row > 0U ? kTpageRowBit : 0U;
    const std::uint16_t tpage_word = static_cast<std::uint16_t>(
        ((color_mode << kTpageColorShift) |
         (static_cast<std::uint16_t>(q->blend_mode) << kTpageBlendShift) | row_bit | page_col) &
        kTpageMask);
    const bool clut_aligned = (q->x % FORMATS_CHARACTER_CLUT_COL_WORDS) == 0U;
    const std::uint16_t clut_word =
        clut_aligned && in_bounds
            ? static_cast<std::uint16_t>((q->x / FORMATS_CHARACTER_CLUT_COL_WORDS) |
                                         (q->y << kClutRowShift))
            : 0U;
    const std::uint16_t words_per_row = static_cast<std::uint16_t>(
        (static_cast<std::uint32_t>(q->texel_width) + texels_per_word - 1U) / texels_per_word);

    *out = formats_character_vram_coords_t{};
    out->header.abi_version = FORMATS_CHARACTER_API_VERSION;
    out->header.struct_size = static_cast<std::uint32_t>(sizeof(*out));
    out->tpage_word = tpage_word;
    out->clut_word = clut_word;
    out->page_column = page_col;
    out->page_row = page_row;
    out->texel_offset_x = static_cast<std::uint16_t>(local_words_x * texels_per_word);
    out->texel_offset_y = local_y;
    out->aligned_words_per_row = words_per_row;
    out->clut_aligned = clut_aligned ? 1U : 0U;
    out->in_bounds = in_bounds ? 1U : 0U;
    return ABI_STATUS_OK;
}

abi_status_t ComputeWindowRect(const formats_character_window_query_t* q,
                               formats_character_window_rect_t* out) noexcept
{
    if (q == nullptr || out == nullptr || q->tile_size_px == 0U)
    {
        return ABI_STATUS_INVALID_ARGUMENT;
    }
    const std::uint32_t total_border = q->border_px * 2U;
    if (q->width_px < total_border || q->height_px < total_border)
    {
        return ABI_STATUS_INVALID_ARGUMENT;
    }
    const std::uint32_t cols = (q->width_px + q->tile_size_px - 1U) / q->tile_size_px;
    const std::uint32_t rows = (q->height_px + q->tile_size_px - 1U) / q->tile_size_px;
    const bool aligned =
        (q->width_px % q->tile_size_px) == 0U && (q->height_px % q->tile_size_px) == 0U;

    *out = formats_character_window_rect_t{};
    out->header.abi_version = FORMATS_CHARACTER_API_VERSION;
    out->header.struct_size = static_cast<std::uint32_t>(sizeof(*out));
    out->inner_x = q->screen_x + static_cast<std::int32_t>(q->border_px);
    out->inner_y = q->screen_y + static_cast<std::int32_t>(q->border_px);
    out->inner_width_px = q->width_px - total_border;
    out->inner_height_px = q->height_px - total_border;
    out->tile_cols = cols;
    out->tile_rows = rows;
    out->total_tiles = cols * rows;
    out->aligned = aligned ? 1U : 0U;
    return ABI_STATUS_OK;
}
} // namespace formats::character::detail
