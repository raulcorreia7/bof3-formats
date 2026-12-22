#pragma once

#include "formats/sprite/abi.h"

#include <cstddef>
#include <cstdint>

namespace formats::sprite::internal
{
inline constexpr std::size_t kMagicOffset = 0U;
inline constexpr std::size_t kVersionOffset = 4U;
inline constexpr std::size_t kFlagsOffset = 6U;
inline constexpr std::size_t kSheetWidthOffset = 8U;
inline constexpr std::size_t kSheetHeightOffset = 10U;
inline constexpr std::size_t kFrameCountOffset = 12U;
inline constexpr std::size_t kClipCountOffset = 14U;
inline constexpr std::size_t kClipFrameCountOffset = 16U;
inline constexpr std::size_t kHeaderReservedOffset = 20U;
inline constexpr std::uint32_t kMaxUint16 = 0xFFFFU;
inline constexpr std::uint32_t kKnownFrameFlags =
    FORMATS_SPRITE_FRAME_FLAG_FLIP_H | FORMATS_SPRITE_FRAME_FLAG_FLIP_V;
inline constexpr std::uint32_t kKnownClipFlags = FORMATS_SPRITE_CLIP_FLAG_LOOP;
inline constexpr std::size_t kByteShift8 = 8U;
inline constexpr std::size_t kByteShift16 = 16U;
inline constexpr std::size_t kByteShift24 = 24U;
inline constexpr std::uint32_t kByteMask = 0xFFU;

inline std::uint16_t read_le16(const std::uint8_t* data) noexcept
{
    return static_cast<std::uint16_t>(static_cast<std::uint16_t>(data[0]) |
                                      (static_cast<std::uint16_t>(data[1]) << kByteShift8));
}

inline std::int16_t read_le_i16(const std::uint8_t* data) noexcept
{
    return static_cast<std::int16_t>(read_le16(data));
}

inline std::uint32_t read_le32(const std::uint8_t* data) noexcept
{
    return static_cast<std::uint32_t>(data[0]) |
           (static_cast<std::uint32_t>(data[1]) << kByteShift8) |
           (static_cast<std::uint32_t>(data[2]) << kByteShift16) |
           (static_cast<std::uint32_t>(data[3]) << kByteShift24);
}

inline void write_le16(std::uint8_t* data, std::uint16_t value) noexcept
{
    data[0] = static_cast<std::uint8_t>(value & kByteMask);
    data[1] = static_cast<std::uint8_t>((value >> kByteShift8) & kByteMask);
}

inline void write_le_i16(std::uint8_t* data, std::int16_t value) noexcept
{
    write_le16(data, static_cast<std::uint16_t>(value));
}

inline void write_le32(std::uint8_t* data, std::uint32_t value) noexcept
{
    data[0] = static_cast<std::uint8_t>(value & kByteMask);
    data[1] = static_cast<std::uint8_t>((value >> kByteShift8) & kByteMask);
    data[2] = static_cast<std::uint8_t>((value >> kByteShift16) & kByteMask);
    data[3] = static_cast<std::uint8_t>((value >> kByteShift24) & kByteMask);
}

inline bool header_ok(const abi_header_t* header, std::size_t minimum_size) noexcept
{
    return abi_header_compatible(header, FORMATS_SPRITE_API_VERSION,
                                 static_cast<std::uint32_t>(minimum_size)) != 0;
}

inline void stamp_header(abi_header_t* header, std::size_t struct_size) noexcept
{
    header->abi_version = FORMATS_SPRITE_API_VERSION;
    header->struct_size = static_cast<std::uint32_t>(struct_size);
}

bool compute_layout(std::size_t frame_count, std::size_t clip_count, std::size_t clip_frame_count,
                    std::size_t* frames_offset, std::size_t* clips_offset,
                    std::size_t* clip_frames_offset, std::size_t* total_bytes) noexcept;

abi_status_t parse_header(const std::uint8_t* data, std::size_t data_size,
                          formats_sprite_sheet_desc_t* out_desc, std::size_t* frames_offset,
                          std::size_t* clips_offset, std::size_t* clip_frames_offset) noexcept;

void read_frame_record(const std::uint8_t* src, formats_sprite_frame_t* out) noexcept;
void write_frame_record(std::uint8_t* dst, const formats_sprite_frame_t& src) noexcept;
void read_clip_record(const std::uint8_t* src, formats_sprite_clip_t* out) noexcept;
void write_clip_record(std::uint8_t* dst, const formats_sprite_clip_t& src) noexcept;
void read_clip_frame_record(const std::uint8_t* src, formats_sprite_clip_frame_t* out) noexcept;
void write_clip_frame_record(std::uint8_t* dst, const formats_sprite_clip_frame_t& src) noexcept;
bool validate_frame_bounds(const formats_sprite_frame_t& frame, std::uint16_t sheet_w,
                           std::uint16_t sheet_h) noexcept;
abi_status_t validate_sheet_contents(const std::uint8_t* data, std::size_t data_size,
                                     formats_sprite_sheet_desc_t* out_desc) noexcept;
} // namespace formats::sprite::internal
