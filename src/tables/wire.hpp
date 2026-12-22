#pragma once

#include <formats/tables/abi.h>

#include <cstddef>
#include <cstdint>
#include <cstring>

namespace formats::tables::detail
{
struct TableMeta
{
    formats_tables_kind_t kind;
    std::uint32_t archive_offset;
    std::uint32_t record_count;
    std::uint32_t record_bytes;
    bool native_game_emi;
    std::uint32_t magic;
    std::uint32_t codec_version;
};

constexpr std::uint32_t kByteShift8 = 8U;
constexpr std::uint32_t kByteShift16 = 16U;
constexpr std::uint32_t kByteShift24 = 24U;
constexpr std::uint32_t kByteMask = 0xFFU;
constexpr std::uint8_t kNibbleShift = 4U;
constexpr std::uint8_t kNibbleMask = 0x0FU;

inline std::uint16_t read_le16(const std::uint8_t* data) noexcept
{
    return static_cast<std::uint16_t>(static_cast<std::uint16_t>(data[0]) |
                                      (static_cast<std::uint16_t>(data[1]) << kByteShift8));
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

inline void write_le32(std::uint8_t* data, std::uint32_t value) noexcept
{
    data[0] = static_cast<std::uint8_t>(value & kByteMask);
    data[1] = static_cast<std::uint8_t>((value >> kByteShift8) & kByteMask);
    data[2] = static_cast<std::uint8_t>((value >> kByteShift16) & kByteMask);
    data[3] = static_cast<std::uint8_t>((value >> kByteShift24) & kByteMask);
}

inline void copy_name(std::uint8_t* dst, const std::uint8_t* src) noexcept
{
    std::memcpy(dst, src, FORMATS_TABLES_NAME_BYTES);
}

const TableMeta* find_meta(std::uint32_t kind) noexcept;

abi_status_t decode_native_record(std::uint32_t kind, const std::uint8_t* bytes,
                                  std::size_t byte_size, formats_tables_record_t* out) noexcept;
abi_status_t encode_native_record(const formats_tables_record_t* rec, std::uint8_t* out,
                                  std::size_t cap, std::size_t* written) noexcept;

abi_status_t decode_ext_record(std::uint32_t kind, const std::uint8_t* bytes, std::size_t byte_size,
                               formats_tables_record_t* out) noexcept;
abi_status_t encode_ext_record(const formats_tables_record_t* rec, std::uint8_t* out,
                               std::size_t cap, std::size_t* written) noexcept;
} // namespace formats::tables::detail
