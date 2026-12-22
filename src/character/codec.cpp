#include "character_internal.hpp"

#include <cstring>

namespace formats::character::detail
{
namespace
{
std::size_t TotalBundleBytes(std::size_t vram_count, std::size_t clut_count,
                             std::size_t anim_count, std::size_t frame_count) noexcept
{
    return FORMATS_CHARACTER_HEADER_BYTES + (vram_count * FORMATS_CHARACTER_VRAM_RECT_BYTES) +
           (clut_count * FORMATS_CHARACTER_CLUT_ENTRY_BYTES) +
           (anim_count * FORMATS_CHARACTER_ANIM_ENTRY_BYTES) +
           (frame_count * FORMATS_CHARACTER_FRAME_BYTES);
}
} // namespace

abi_status_t ParseBundleHeader(const std::uint8_t* data, std::size_t size,
                               formats_character_bundle_desc_t* out) noexcept
{
    if (data == nullptr || out == nullptr)
    {
        return ABI_STATUS_INVALID_ARGUMENT;
    }
    if (size < FORMATS_CHARACTER_HEADER_BYTES)
    {
        return ABI_STATUS_CORRUPT_DATA;
    }
    const std::uint32_t magic = ReadLe32(data + 0U);
    const std::uint16_t version = ReadLe16(data + 4U);
    if (magic != FORMATS_CHARACTER_MAGIC)
    {
        return ABI_STATUS_CORRUPT_DATA;
    }
    if (version != FORMATS_CHARACTER_FORMAT_VERSION)
    {
        return ABI_STATUS_UNSUPPORTED;
    }
    const std::uint16_t section_count = ReadLe16(data + 6U);
    const std::uint32_t character_id = ReadLe32(data + 8U);
    const std::uint16_t vram_count = ReadLe16(data + 12U);
    const std::uint16_t clut_count = ReadLe16(data + 14U);
    const std::uint16_t anim_count = ReadLe16(data + 16U);
    const std::uint16_t frame_count = ReadLe16(data + 18U);
    const std::uint32_t flags = ReadLe32(data + 20U);
    const std::size_t needed = TotalBundleBytes(vram_count, clut_count, anim_count, frame_count);
    if (size < needed)
    {
        return ABI_STATUS_CORRUPT_DATA;
    }
    *out = formats_character_bundle_desc_t{};
    out->header.abi_version = FORMATS_CHARACTER_API_VERSION;
    out->header.struct_size = static_cast<std::uint32_t>(sizeof(*out));
    out->character_id = character_id;
    out->format_version = version;
    out->section_count = section_count;
    out->vram_rect_count = vram_count;
    out->clut_count = clut_count;
    out->anim_count = anim_count;
    out->frame_count = frame_count;
    out->flags = flags;
    return ABI_STATUS_OK;
}

abi_status_t EncodeBundle(const formats_character_encode_request_t* req,
                          std::size_t* out_written) noexcept
{
    if (req->desc == nullptr || req->out_data == nullptr || out_written == nullptr ||
        (req->vram_rect_count > 0U && req->vram_rects == nullptr) ||
        (req->clut_count > 0U && req->cluts == nullptr) ||
        (req->anim_count > 0U && req->anims == nullptr) ||
        (req->frame_count > 0U && req->frames == nullptr))
    {
        return ABI_STATUS_INVALID_ARGUMENT;
    }
    for (std::size_t i = 0U; i < req->vram_rect_count; ++i)
    {
        if (!ValidateVramRect(req->vram_rects[i]))
        {
            return ABI_STATUS_INVALID_ARGUMENT;
        }
    }
    for (std::size_t i = 0U; i < req->clut_count; ++i)
    {
        if (!ValidateClut(req->cluts[i]))
        {
            return ABI_STATUS_INVALID_ARGUMENT;
        }
    }
    for (std::size_t i = 0U; i < req->anim_count; ++i)
    {
        const std::size_t end =
            static_cast<std::size_t>(req->anims[i].first_frame_index) + req->anims[i].frame_count;
        if (end > req->frame_count)
        {
            return ABI_STATUS_INVALID_ARGUMENT;
        }
    }
    for (std::size_t i = 0U; i < req->frame_count; ++i)
    {
        if ((req->vram_rect_count > 0U && req->frames[i].vram_rect_index >= req->vram_rect_count) ||
            (req->clut_count > 0U && req->frames[i].clut_index >= req->clut_count))
        {
            return ABI_STATUS_INVALID_ARGUMENT;
        }
    }
    const std::size_t needed =
        TotalBundleBytes(req->vram_rect_count, req->clut_count, req->anim_count, req->frame_count);
    if (req->out_capacity < needed)
    {
        return ABI_STATUS_BUFFER_TOO_SMALL;
    }

    std::uint8_t* p = req->out_data;
    std::memset(p, 0, FORMATS_CHARACTER_HEADER_BYTES);
    WriteLe32(p + 0U, FORMATS_CHARACTER_MAGIC);
    WriteLe16(p + 4U, FORMATS_CHARACTER_FORMAT_VERSION);
    WriteLe16(p + 6U, req->desc->section_count);
    WriteLe32(p + 8U, req->desc->character_id);
    WriteLe16(p + 12U, static_cast<std::uint16_t>(req->vram_rect_count));
    WriteLe16(p + 14U, static_cast<std::uint16_t>(req->clut_count));
    WriteLe16(p + 16U, static_cast<std::uint16_t>(req->anim_count));
    WriteLe16(p + 18U, static_cast<std::uint16_t>(req->frame_count));
    WriteLe32(p + 20U, req->desc->flags);
    p += FORMATS_CHARACTER_HEADER_BYTES;

    for (std::size_t i = 0U; i < req->vram_rect_count; ++i)
    {
        WriteVramRect(p, req->vram_rects[i]);
        p += FORMATS_CHARACTER_VRAM_RECT_BYTES;
    }
    for (std::size_t i = 0U; i < req->clut_count; ++i)
    {
        WriteClut(p, req->cluts[i]);
        p += FORMATS_CHARACTER_CLUT_ENTRY_BYTES;
    }
    for (std::size_t i = 0U; i < req->anim_count; ++i)
    {
        WriteAnim(p, req->anims[i]);
        p += FORMATS_CHARACTER_ANIM_ENTRY_BYTES;
    }
    for (std::size_t i = 0U; i < req->frame_count; ++i)
    {
        WriteFrame(p, req->frames[i]);
        p += FORMATS_CHARACTER_FRAME_BYTES;
    }
    *out_written = needed;
    return ABI_STATUS_OK;
}

abi_status_t DecodeBundle(const formats_character_decode_request_t* req,
                          formats_character_decode_result_t* out) noexcept
{
    formats_character_bundle_desc_t desc{};
    const abi_status_t status = ParseBundleHeader(req->data, req->data_size, &desc);
    if (status != ABI_STATUS_OK)
    {
        return status;
    }
    if (desc.vram_rect_count > req->vram_rect_capacity || desc.clut_count > req->clut_capacity ||
        desc.anim_count > req->anim_capacity || desc.frame_count > req->frame_capacity)
    {
        return ABI_STATUS_BUFFER_TOO_SMALL;
    }
    const std::uint8_t* p = req->data + FORMATS_CHARACTER_HEADER_BYTES;
    for (std::size_t i = 0U; i < desc.vram_rect_count; ++i)
    {
        ReadVramRect(p, &req->out_vram_rects[i]);
        if (!ValidateVramRect(req->out_vram_rects[i]))
        {
            return ABI_STATUS_CORRUPT_DATA;
        }
        p += FORMATS_CHARACTER_VRAM_RECT_BYTES;
    }
    for (std::size_t i = 0U; i < desc.clut_count; ++i)
    {
        ReadClut(p, &req->out_cluts[i]);
        if (!ValidateClut(req->out_cluts[i]))
        {
            return ABI_STATUS_CORRUPT_DATA;
        }
        p += FORMATS_CHARACTER_CLUT_ENTRY_BYTES;
    }
    for (std::size_t i = 0U; i < desc.anim_count; ++i)
    {
        ReadAnim(p, &req->out_anims[i]);
        const std::size_t end =
            static_cast<std::size_t>(req->out_anims[i].first_frame_index) +
            req->out_anims[i].frame_count;
        if (end > desc.frame_count)
        {
            return ABI_STATUS_CORRUPT_DATA;
        }
        p += FORMATS_CHARACTER_ANIM_ENTRY_BYTES;
    }
    for (std::size_t i = 0U; i < desc.frame_count; ++i)
    {
        ReadFrame(p, &req->out_frames[i]);
        if ((desc.vram_rect_count > 0U && req->out_frames[i].vram_rect_index >= desc.vram_rect_count) ||
            (desc.clut_count > 0U && req->out_frames[i].clut_index >= desc.clut_count))
        {
            return ABI_STATUS_CORRUPT_DATA;
        }
        p += FORMATS_CHARACTER_FRAME_BYTES;
    }
    *out = formats_character_decode_result_t{};
    out->header.abi_version = FORMATS_CHARACTER_API_VERSION;
    out->header.struct_size = static_cast<std::uint32_t>(sizeof(*out));
    out->desc = desc;
    out->vram_rects_written = desc.vram_rect_count;
    out->cluts_written = desc.clut_count;
    out->anims_written = desc.anim_count;
    out->frames_written = desc.frame_count;
    return ABI_STATUS_OK;
}
} // namespace formats::character::detail
