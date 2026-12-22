#pragma once

#include "formats/area/abi.h"

#include <cstddef>
#include <cstdint>

namespace formats::area::internal
{
inline constexpr std::size_t kByteShift8 = 8U;
inline constexpr std::size_t kByteShift16 = 16U;
inline constexpr std::size_t kByteShift24 = 24U;
inline constexpr std::uint32_t kByteMask = 0xFFU;
inline constexpr std::uint32_t kMaxUint16 = 0xFFFFU;
inline constexpr std::size_t kWordBytes = 4U;
inline constexpr std::uint8_t kKnownCellFlags =
    FORMATS_AREA_CELL_FLAG_WALKABLE | FORMATS_AREA_CELL_FLAG_TRIGGER |
    FORMATS_AREA_CELL_FLAG_EXIT | FORMATS_AREA_CELL_FLAG_WATER |
    FORMATS_AREA_CELL_FLAG_BLOCKED;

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
    return abi_header_compatible(header, FORMATS_AREA_API_VERSION,
                                 static_cast<std::uint32_t>(minimum_size)) != 0;
}

inline void stamp_header(abi_header_t* header, std::size_t struct_size) noexcept
{
    header->abi_version = FORMATS_AREA_API_VERSION;
    header->struct_size = static_cast<std::uint32_t>(struct_size);
}

inline std::size_t align4(std::size_t value) noexcept
{
    return (value + (kWordBytes - 1U)) & ~(kWordBytes - 1U);
}

bool compute_area_layout(std::size_t cell_count, std::size_t exit_count,
                         std::size_t* cells_offset, std::size_t* exits_offset,
                         std::size_t* total_bytes) noexcept;
abi_status_t parse_area_header(const std::uint8_t* data, std::size_t data_size,
                               formats_area_desc_t* out_desc, std::size_t* cells_offset,
                               std::size_t* exits_offset) noexcept;
void write_area_header(std::uint8_t* dst, const formats_area_desc_t& desc,
                       std::uint16_t exit_count) noexcept;
void read_cell(const std::uint8_t* src, formats_area_cell_t* out) noexcept;
void write_cell(std::uint8_t* dst, const formats_area_cell_t& src) noexcept;
void read_exit(const std::uint8_t* src, formats_area_exit_t* out) noexcept;
void write_exit(std::uint8_t* dst, const formats_area_exit_t& src) noexcept;
bool validate_exit_bounds(const formats_area_exit_t& exit_item, std::uint16_t width,
                          std::uint16_t height) noexcept;
abi_status_t validate_area_contents(const std::uint8_t* data, std::size_t data_size,
                                    formats_area_desc_t* out_desc) noexcept;
abi_status_t inspect_bundle_bytes(const std::uint8_t* data, std::size_t data_size,
                                  formats_area_bundle_info_t* out_info) noexcept;
} // namespace formats::area::internal
