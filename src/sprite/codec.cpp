#include "sprite_internal.hpp"

#include <limits>

namespace formats::sprite::internal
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

bool compute_layout(std::size_t frame_count, std::size_t clip_count, std::size_t clip_frame_count,
                    std::size_t* frames_offset, std::size_t* clips_offset,
                    std::size_t* clip_frames_offset, std::size_t* total_bytes) noexcept
{
    std::size_t frames_bytes = 0U;
    std::size_t clips_bytes = 0U;
    std::size_t clip_frames_bytes = 0U;
    std::size_t clips_off = 0U;
    std::size_t clip_frames_off = 0U;
    std::size_t total = 0U;
    if (mul_overflow(frame_count, FORMATS_SPRITE_FRAME_RECORD_BYTES, &frames_bytes) ||
        mul_overflow(clip_count, FORMATS_SPRITE_CLIP_RECORD_BYTES, &clips_bytes) ||
        mul_overflow(clip_frame_count, FORMATS_SPRITE_CLIP_FRAME_RECORD_BYTES, &clip_frames_bytes) ||
        add_overflow(FORMATS_SPRITE_HEADER_BYTES, frames_bytes, &clips_off) ||
        add_overflow(clips_off, clips_bytes, &clip_frames_off) ||
        add_overflow(clip_frames_off, clip_frames_bytes, &total))
    {
        return false;
    }
    if (frames_offset != nullptr)
    {
        *frames_offset = FORMATS_SPRITE_HEADER_BYTES;
    }
    if (clips_offset != nullptr)
    {
        *clips_offset = clips_off;
    }
    if (clip_frames_offset != nullptr)
    {
        *clip_frames_offset = clip_frames_off;
    }
    if (total_bytes != nullptr)
    {
        *total_bytes = total;
    }
    return true;
}

abi_status_t parse_header(const std::uint8_t* data, std::size_t data_size,
                          formats_sprite_sheet_desc_t* out_desc, std::size_t* frames_offset,
                          std::size_t* clips_offset, std::size_t* clip_frames_offset) noexcept
{
    if (data == nullptr || data_size < FORMATS_SPRITE_HEADER_BYTES)
    {
        return ABI_STATUS_CORRUPT_DATA;
    }
    if (read_le32(data + kMagicOffset) != FORMATS_SPRITE_MAGIC)
    {
        return ABI_STATUS_CORRUPT_DATA;
    }
    if (read_le16(data + kVersionOffset) != FORMATS_SPRITE_FORMAT_VERSION)
    {
        return ABI_STATUS_UNSUPPORTED;
    }
    formats_sprite_sheet_desc_t desc{};
    stamp_header(&desc.header, sizeof(desc));
    desc.flags = read_le16(data + kFlagsOffset);
    desc.sheet_width = read_le16(data + kSheetWidthOffset);
    desc.sheet_height = read_le16(data + kSheetHeightOffset);
    desc.frame_count = read_le16(data + kFrameCountOffset);
    desc.clip_count = read_le16(data + kClipCountOffset);
    desc.clip_frame_count = read_le32(data + kClipFrameCountOffset);

    std::size_t total = 0U;
    if (!compute_layout(desc.frame_count, desc.clip_count, desc.clip_frame_count, frames_offset,
                        clips_offset, clip_frames_offset, &total) ||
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

void read_frame_record(const std::uint8_t* src, formats_sprite_frame_t* out) noexcept
{
    *out = formats_sprite_frame_t{};
    stamp_header(&out->header, sizeof(*out));
    out->frame_id = read_le32(src + 0U);
    out->x = read_le16(src + 4U);
    out->y = read_le16(src + 6U);
    out->w = read_le16(src + 8U);
    out->h = read_le16(src + 10U);
    out->pivot_x = read_le_i16(src + 12U);
    out->pivot_y = read_le_i16(src + 14U);
    out->palette_index = read_le16(src + 16U);
    out->flags = read_le16(src + 18U);
}

void write_frame_record(std::uint8_t* dst, const formats_sprite_frame_t& src) noexcept
{
    write_le32(dst + 0U, src.frame_id);
    write_le16(dst + 4U, src.x);
    write_le16(dst + 6U, src.y);
    write_le16(dst + 8U, src.w);
    write_le16(dst + 10U, src.h);
    write_le_i16(dst + 12U, src.pivot_x);
    write_le_i16(dst + 14U, src.pivot_y);
    write_le16(dst + 16U, src.palette_index);
    write_le16(dst + 18U, src.flags);
}

void read_clip_record(const std::uint8_t* src, formats_sprite_clip_t* out) noexcept
{
    *out = formats_sprite_clip_t{};
    stamp_header(&out->header, sizeof(*out));
    out->clip_id = read_le32(src + 0U);
    out->first_frame_index = read_le32(src + 4U);
    out->frame_ref_count = read_le16(src + 8U);
    out->flags = read_le16(src + 10U);
}

void write_clip_record(std::uint8_t* dst, const formats_sprite_clip_t& src) noexcept
{
    write_le32(dst + 0U, src.clip_id);
    write_le32(dst + 4U, src.first_frame_index);
    write_le16(dst + 8U, src.frame_ref_count);
    write_le16(dst + 10U, src.flags);
}

void read_clip_frame_record(const std::uint8_t* src, formats_sprite_clip_frame_t* out) noexcept
{
    *out = formats_sprite_clip_frame_t{};
    stamp_header(&out->header, sizeof(*out));
    out->frame_array_index = read_le32(src + 0U);
    out->duration_ticks = read_le16(src + 4U);
    out->reserved = read_le16(src + 6U);
}

void write_clip_frame_record(std::uint8_t* dst, const formats_sprite_clip_frame_t& src) noexcept
{
    write_le32(dst + 0U, src.frame_array_index);
    write_le16(dst + 4U, src.duration_ticks);
    write_le16(dst + 6U, src.reserved);
}

bool validate_frame_bounds(const formats_sprite_frame_t& frame, std::uint16_t sheet_w,
                           std::uint16_t sheet_h) noexcept
{
    const std::uint32_t right = static_cast<std::uint32_t>(frame.x) + static_cast<std::uint32_t>(frame.w);
    const std::uint32_t bottom = static_cast<std::uint32_t>(frame.y) + static_cast<std::uint32_t>(frame.h);
    return right <= sheet_w && bottom <= sheet_h && (frame.flags & ~kKnownFrameFlags) == 0U;
}

abi_status_t validate_sheet_contents(const std::uint8_t* data, std::size_t data_size,
                                     formats_sprite_sheet_desc_t* out_desc) noexcept
{
    formats_sprite_sheet_desc_t desc{};
    std::size_t frames_off = 0U;
    std::size_t clips_off = 0U;
    std::size_t clip_frames_off = 0U;
    const abi_status_t status =
        parse_header(data, data_size, &desc, &frames_off, &clips_off, &clip_frames_off);
    if (status != ABI_STATUS_OK)
    {
        return status;
    }
    for (std::size_t i = 0U; i < desc.frame_count; ++i)
    {
        formats_sprite_frame_t frame{};
        read_frame_record(data + frames_off + (i * FORMATS_SPRITE_FRAME_RECORD_BYTES), &frame);
        if (!validate_frame_bounds(frame, desc.sheet_width, desc.sheet_height))
        {
            return ABI_STATUS_CORRUPT_DATA;
        }
    }
    for (std::size_t i = 0U; i < desc.clip_count; ++i)
    {
        formats_sprite_clip_t clip{};
        read_clip_record(data + clips_off + (i * FORMATS_SPRITE_CLIP_RECORD_BYTES), &clip);
        const std::uint64_t end =
            static_cast<std::uint64_t>(clip.first_frame_index) + clip.frame_ref_count;
        if (end > desc.clip_frame_count || (clip.flags & ~kKnownClipFlags) != 0U)
        {
            return ABI_STATUS_CORRUPT_DATA;
        }
    }
    for (std::size_t i = 0U; i < desc.clip_frame_count; ++i)
    {
        formats_sprite_clip_frame_t cf{};
        read_clip_frame_record(
            data + clip_frames_off + (i * FORMATS_SPRITE_CLIP_FRAME_RECORD_BYTES), &cf);
        if (cf.frame_array_index >= desc.frame_count)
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
} // namespace formats::sprite::internal
