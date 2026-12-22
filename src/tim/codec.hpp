#pragma once

#include "formats/tim/abi.h"

#include <cstddef>
#include <cstdint>

namespace formats::tim::detail
{
inline constexpr std::uint32_t kByteMask = 0xFFU;
inline constexpr std::uint32_t kShiftByte1 = 8U;
inline constexpr std::uint32_t kShiftByte2 = 16U;
inline constexpr std::uint32_t kShiftByte3 = 24U;

inline std::uint16_t ReadLe16(const std::uint8_t* data) noexcept
{
    return static_cast<std::uint16_t>(static_cast<std::uint16_t>(data[0]) |
                                      static_cast<std::uint16_t>(data[1]) << kShiftByte1);
}

inline std::uint32_t ReadLe32(const std::uint8_t* data) noexcept
{
    return static_cast<std::uint32_t>(data[0]) |
           (static_cast<std::uint32_t>(data[1]) << kShiftByte1) |
           (static_cast<std::uint32_t>(data[2]) << kShiftByte2) |
           (static_cast<std::uint32_t>(data[3]) << kShiftByte3);
}

inline void WriteLe16(std::uint8_t* data, std::uint16_t value) noexcept
{
    data[0] = static_cast<std::uint8_t>(value & kByteMask);
    data[1] = static_cast<std::uint8_t>((value >> kShiftByte1) & kByteMask);
}

inline void WriteLe32(std::uint8_t* data, std::uint32_t value) noexcept
{
    data[0] = static_cast<std::uint8_t>(value & kByteMask);
    data[1] = static_cast<std::uint8_t>((value >> kShiftByte1) & kByteMask);
    data[2] = static_cast<std::uint8_t>((value >> kShiftByte2) & kByteMask);
    data[3] = static_cast<std::uint8_t>((value >> kShiftByte3) & kByteMask);
}

void DecodeRgb555Pixel(std::uint16_t word, std::uint32_t color_mode, bool zero_transparent,
                       std::uint8_t* dst) noexcept;
std::uint16_t EncodeRgb555Pixel(const std::uint8_t* src, std::uint8_t alpha_threshold,
                                bool stp_for_semi) noexcept;

abi_status_t ParseTim(const std::uint8_t* data, std::size_t size,
                      formats_tim_inspect_result_t* out) noexcept;
abi_status_t DecodeTimRgba(const formats_tim_decode_request_t* request,
                           const formats_tim_inspect_result_t& info,
                           std::size_t* bytes_written) noexcept;
abi_status_t EncodeTim(const formats_tim_encode_request_t* request,
                       formats_tim_encode_result_t* result) noexcept;
} // namespace formats::tim::detail
