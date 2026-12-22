#pragma once

#include "formats/script/abi.h"

#include <cstddef>
#include <cstdint>

namespace formats::script::detail
{
inline constexpr std::size_t kMinTableBytes =
    FORMATS_SCRIPT_DIR_WORD_BYTES + FORMATS_SCRIPT_TABLE_WORD_BYTES;
inline constexpr std::size_t kOffMagic = 0x00U;
inline constexpr std::size_t kOffVersion = 0x04U;
inline constexpr std::size_t kOffFlags = 0x06U;
inline constexpr std::size_t kOffJumpCount = 0x08U;
inline constexpr std::size_t kOffCodeOffset = 0x0AU;
inline constexpr std::size_t kOffCodeSize = 0x0CU;

inline constexpr std::size_t kOperandBytesNone = 0U;
inline constexpr std::size_t kOperandBytesByte = 1U;
inline constexpr std::size_t kOperandBytesWord16 = 2U;
inline constexpr std::size_t kOperandBytesTwoWords16 = 4U;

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

abi_status_t ParseScriptTable(const std::uint8_t* data, std::size_t size,
                              formats_script_table_info_t* out) noexcept;
abi_status_t LookupTableRecord(const std::uint8_t* data, std::size_t size,
                               std::uint32_t section_index, std::uint32_t slot_index,
                               std::size_t* out_offset, std::size_t* out_length) noexcept;

abi_status_t EncodeBytecodeStream(std::uint16_t flags, const std::uint16_t* jump_targets,
                                  std::size_t jump_count, const std::uint8_t* code,
                                  std::size_t code_size, std::uint8_t* out_data,
                                  std::size_t out_capacity, std::size_t* out_written) noexcept;
abi_status_t ParseStreamHeader(const std::uint8_t* data, std::size_t size,
                               formats_script_stream_header_t* out) noexcept;
abi_status_t ReadJumpTable(const std::uint8_t* data, std::size_t size, std::uint16_t* out_targets,
                           std::size_t target_capacity, std::size_t* out_written) noexcept;
abi_status_t StepInstruction(const std::uint8_t* data, std::size_t size, std::uint32_t cursor,
                             formats_script_step_result_t* out) noexcept;
abi_status_t ValidateBytecodeStream(const std::uint8_t* data, std::size_t size,
                                    formats_script_validate_result_t* out) noexcept;
} // namespace formats::script::detail
