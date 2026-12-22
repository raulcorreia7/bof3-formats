#pragma once

#include "formats/character/abi.h"

#include <cstddef>
#include <cstdint>

namespace formats::character::detail
{
inline constexpr std::uint8_t kBpp4 = 4U;
inline constexpr std::uint8_t kBpp8 = 8U;
inline constexpr std::uint8_t kBpp16 = 16U;
inline constexpr std::uint16_t kClutRowShift = 6U;
inline constexpr std::uint16_t kTpageBlendShift = 5U;
inline constexpr std::uint16_t kTpageColorShift = 7U;
inline constexpr std::uint16_t kTpageRowBit = 0x10U;
inline constexpr std::uint16_t kTpageMask = 0x01FFU;
inline constexpr std::uint8_t kMaxBlendMode = 3U;

inline std::uint16_t ReadLe16(const std::uint8_t* data) noexcept
{
    return static_cast<std::uint16_t>(static_cast<std::uint16_t>(data[0]) |
                                      static_cast<std::uint16_t>(data[1]) << 8U);
}

inline std::uint32_t ReadLe32(const std::uint8_t* data) noexcept
{
    return static_cast<std::uint32_t>(data[0]) | (static_cast<std::uint32_t>(data[1]) << 8U) |
           (static_cast<std::uint32_t>(data[2]) << 16U) |
           (static_cast<std::uint32_t>(data[3]) << 24U);
}

inline void WriteLe16(std::uint8_t* data, std::uint16_t value) noexcept
{
    data[0] = static_cast<std::uint8_t>(value & 0xFFU);
    data[1] = static_cast<std::uint8_t>((value >> 8U) & 0xFFU);
}

inline void WriteLe32(std::uint8_t* data, std::uint32_t value) noexcept
{
    data[0] = static_cast<std::uint8_t>(value & 0xFFU);
    data[1] = static_cast<std::uint8_t>((value >> 8U) & 0xFFU);
    data[2] = static_cast<std::uint8_t>((value >> 16U) & 0xFFU);
    data[3] = static_cast<std::uint8_t>((value >> 24U) & 0xFFU);
}

bool ValidateVramRect(const formats_character_vram_rect_t& r) noexcept;
bool ValidateClut(const formats_character_clut_entry_t& c) noexcept;
void ReadVramRect(const std::uint8_t* p, formats_character_vram_rect_t* out) noexcept;
void WriteVramRect(std::uint8_t* p, const formats_character_vram_rect_t& r) noexcept;
void ReadClut(const std::uint8_t* p, formats_character_clut_entry_t* out) noexcept;
void WriteClut(std::uint8_t* p, const formats_character_clut_entry_t& c) noexcept;
void ReadAnim(const std::uint8_t* p, formats_character_anim_entry_t* out) noexcept;
void WriteAnim(std::uint8_t* p, const formats_character_anim_entry_t& a) noexcept;
void ReadFrame(const std::uint8_t* p, formats_character_frame_t* out) noexcept;
void WriteFrame(std::uint8_t* p, const formats_character_frame_t& f) noexcept;

abi_status_t ParseBundleHeader(const std::uint8_t* data, std::size_t size,
                               formats_character_bundle_desc_t* out) noexcept;
abi_status_t EncodeBundle(const formats_character_encode_request_t* request,
                          std::size_t* out_written) noexcept;
abi_status_t DecodeBundle(const formats_character_decode_request_t* request,
                          formats_character_decode_result_t* out) noexcept;
abi_status_t LookupAnim(const std::uint8_t* data, std::size_t size, std::uint32_t anim_id,
                        formats_character_anim_result_t* out) noexcept;
abi_status_t LookupFrame(const std::uint8_t* data, std::size_t size, std::uint32_t frame_id,
                         formats_character_frame_result_t* out) noexcept;

abi_status_t ComputeVramCoords(const formats_character_vram_query_t* query,
                               formats_character_vram_coords_t* out) noexcept;
abi_status_t ComputeWindowRect(const formats_character_window_query_t* query,
                               formats_character_window_rect_t* out) noexcept;
} // namespace formats::character::detail
