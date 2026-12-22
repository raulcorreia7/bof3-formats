#pragma once

#include "formats/font/abi.h"

#include <cstddef>
#include <cstdint>

namespace formats::font::internal
{
inline constexpr std::size_t kByteShift8 = 8U;
inline constexpr std::size_t kByteShift16 = 16U;
inline constexpr std::size_t kByteShift24 = 24U;
inline constexpr std::uint32_t kByteMask = 0xFFU;
inline constexpr std::uint32_t kMaxUint16 = 0xFFFFU;
inline constexpr std::uint32_t kBitsPerByte = 8U;
inline constexpr std::uint32_t kNibbleShift = 4U;
inline constexpr std::uint8_t kNibbleMask = 0x0FU;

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
    return abi_header_compatible(header, FORMATS_FONT_API_VERSION,
                                 static_cast<std::uint32_t>(minimum_size)) != 0;
}

inline void stamp_header(abi_header_t* header, std::size_t struct_size) noexcept
{
    header->abi_version = FORMATS_FONT_API_VERSION;
    header->struct_size = static_cast<std::uint32_t>(struct_size);
}

inline bool valid_bpp(std::uint32_t bpp) noexcept
{
    return bpp == FORMATS_FONT_BPP_1 || bpp == FORMATS_FONT_BPP_4 || bpp == FORMATS_FONT_BPP_8;
}

bool packed_bytes_for(std::size_t width, std::size_t height, std::uint32_t bpp,
                      std::size_t* out_bytes) noexcept;
bool compute_sheet_layout(std::size_t metric_count, std::size_t kerning_count,
                          std::size_t pixel_bytes, std::size_t* metrics_offset,
                          std::size_t* kerning_offset, std::size_t* pixels_offset,
                          std::size_t* total_bytes) noexcept;
abi_status_t parse_header(const std::uint8_t* data, std::size_t data_size,
                          formats_font_sheet_desc_t* out_desc, std::size_t* metrics_offset,
                          std::size_t* kerning_offset, std::size_t* pixels_offset) noexcept;
void read_metric(const std::uint8_t* src, formats_font_glyph_metric_t* out) noexcept;
void write_metric(std::uint8_t* dst, const formats_font_glyph_metric_t& src) noexcept;
void read_kerning(const std::uint8_t* src, formats_font_kerning_pair_t* out) noexcept;
void write_kerning(std::uint8_t* dst, const formats_font_kerning_pair_t& src) noexcept;
abi_status_t validate_sheet_contents(const std::uint8_t* data, std::size_t data_size,
                                     formats_font_sheet_desc_t* out_desc) noexcept;
} // namespace formats::font::internal
