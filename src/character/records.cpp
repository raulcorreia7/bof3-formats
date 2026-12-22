#include "character_internal.hpp"

namespace formats::character::detail
{
namespace
{
bool ValidBpp(std::uint8_t bpp) noexcept
{
    return bpp == kBpp4 || bpp == kBpp8 || bpp == kBpp16;
}
} // namespace

bool ValidateVramRect(const formats_character_vram_rect_t& r) noexcept
{
    return r.width > 0U && r.height > 0U &&
           (static_cast<std::size_t>(r.x) + r.width) <= FORMATS_CHARACTER_VRAM_WIDTH &&
           (static_cast<std::size_t>(r.y) + r.height) <= FORMATS_CHARACTER_VRAM_HEIGHT &&
           ValidBpp(r.bpp);
}

bool ValidateClut(const formats_character_clut_entry_t& c) noexcept
{
    return c.x < FORMATS_CHARACTER_VRAM_WIDTH && c.y < FORMATS_CHARACTER_VRAM_HEIGHT &&
           (c.x % FORMATS_CHARACTER_CLUT_COL_WORDS) == 0U && c.color_count > 0U;
}

void ReadVramRect(const std::uint8_t* p, formats_character_vram_rect_t* out) noexcept
{
    *out = formats_character_vram_rect_t{};
    out->header.abi_version = FORMATS_CHARACTER_API_VERSION;
    out->header.struct_size = static_cast<std::uint32_t>(sizeof(*out));
    out->rect_id = ReadLe32(p + 0U);
    out->x = ReadLe16(p + 4U);
    out->y = ReadLe16(p + 6U);
    out->width = ReadLe16(p + 8U);
    out->height = ReadLe16(p + 10U);
    out->bpp = p[12];
    out->page_column = p[13];
    out->page_row = p[14];
    out->flags = p[15];
}

void WriteVramRect(std::uint8_t* p, const formats_character_vram_rect_t& r) noexcept
{
    WriteLe32(p + 0U, r.rect_id);
    WriteLe16(p + 4U, r.x);
    WriteLe16(p + 6U, r.y);
    WriteLe16(p + 8U, r.width);
    WriteLe16(p + 10U, r.height);
    p[12] = r.bpp;
    p[13] = r.page_column;
    p[14] = r.page_row;
    p[15] = r.flags;
}

void ReadClut(const std::uint8_t* p, formats_character_clut_entry_t* out) noexcept
{
    *out = formats_character_clut_entry_t{};
    out->header.abi_version = FORMATS_CHARACTER_API_VERSION;
    out->header.struct_size = static_cast<std::uint32_t>(sizeof(*out));
    out->clut_id = ReadLe32(p + 0U);
    out->x = ReadLe16(p + 4U);
    out->y = ReadLe16(p + 6U);
    out->color_count = ReadLe16(p + 8U);
    out->bank_index = ReadLe16(p + 10U);
}

void WriteClut(std::uint8_t* p, const formats_character_clut_entry_t& c) noexcept
{
    WriteLe32(p + 0U, c.clut_id);
    WriteLe16(p + 4U, c.x);
    WriteLe16(p + 6U, c.y);
    WriteLe16(p + 8U, c.color_count);
    WriteLe16(p + 10U, c.bank_index);
}

void ReadAnim(const std::uint8_t* p, formats_character_anim_entry_t* out) noexcept
{
    *out = formats_character_anim_entry_t{};
    out->header.abi_version = FORMATS_CHARACTER_API_VERSION;
    out->header.struct_size = static_cast<std::uint32_t>(sizeof(*out));
    out->anim_id = ReadLe32(p + 0U);
    out->first_frame_index = ReadLe16(p + 4U);
    out->frame_count = ReadLe16(p + 6U);
    out->ticks_per_frame = ReadLe16(p + 8U);
    out->flags = ReadLe16(p + 10U);
}

void WriteAnim(std::uint8_t* p, const formats_character_anim_entry_t& a) noexcept
{
    WriteLe32(p + 0U, a.anim_id);
    WriteLe16(p + 4U, a.first_frame_index);
    WriteLe16(p + 6U, a.frame_count);
    WriteLe16(p + 8U, a.ticks_per_frame);
    WriteLe16(p + 10U, a.flags);
}

void ReadFrame(const std::uint8_t* p, formats_character_frame_t* out) noexcept
{
    *out = formats_character_frame_t{};
    out->header.abi_version = FORMATS_CHARACTER_API_VERSION;
    out->header.struct_size = static_cast<std::uint32_t>(sizeof(*out));
    out->frame_id = ReadLe32(p + 0U);
    out->vram_rect_index = ReadLe16(p + 4U);
    out->clut_index = ReadLe16(p + 6U);
    out->u = p[8];
    out->v = p[9];
    out->width = p[10];
    out->height = p[11];
    out->origin_x = static_cast<std::int16_t>(ReadLe16(p + 12U));
    out->origin_y = static_cast<std::int16_t>(ReadLe16(p + 14U));
}

void WriteFrame(std::uint8_t* p, const formats_character_frame_t& f) noexcept
{
    WriteLe32(p + 0U, f.frame_id);
    WriteLe16(p + 4U, f.vram_rect_index);
    WriteLe16(p + 6U, f.clut_index);
    p[8] = f.u;
    p[9] = f.v;
    p[10] = f.width;
    p[11] = f.height;
    WriteLe16(p + 12U, static_cast<std::uint16_t>(f.origin_x));
    WriteLe16(p + 14U, static_cast<std::uint16_t>(f.origin_y));
}
} // namespace formats::character::detail
