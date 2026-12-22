#pragma once

#include "formats/exe/abi.h"

#include <cstddef>
#include <cstdint>

namespace formats::exe::detail
{
inline constexpr char kPsxExeMagic[FORMATS_EXE_MAGIC_BYTES] = {'P', 'S', '-', 'X',
                                                               ' ', 'E', 'X', 'E'};

inline constexpr std::size_t kOffInitialPc = 0x10U;
inline constexpr std::size_t kOffInitialGp = 0x14U;
inline constexpr std::size_t kOffLoadAddress = 0x18U;
inline constexpr std::size_t kOffTextSize = 0x1CU;
inline constexpr std::size_t kOffDataAddress = 0x20U;
inline constexpr std::size_t kOffDataSize = 0x24U;
inline constexpr std::size_t kOffBssAddress = 0x28U;
inline constexpr std::size_t kOffBssSize = 0x2CU;
inline constexpr std::size_t kOffSpBase = 0x30U;
inline constexpr std::size_t kOffSpOffset = 0x34U;
inline constexpr std::size_t kWordBytes = 4U;

inline constexpr std::size_t kOvOffMagic = 0x00U;
inline constexpr std::size_t kOvOffVersion = 0x04U;
inline constexpr std::size_t kOvOffId = 0x08U;
inline constexpr std::size_t kOvOffLoadAddress = 0x0CU;
inline constexpr std::size_t kOvOffTextSize = 0x10U;
inline constexpr std::size_t kOvOffBssSize = 0x14U;
inline constexpr std::size_t kOvOffEntryOffset = 0x18U;
inline constexpr std::size_t kOvOffFlags = 0x1CU;

std::uint32_t ReadLe32(const std::uint8_t* data) noexcept;
void WriteLe32(std::uint8_t* data, std::uint32_t value) noexcept;
bool HasPsxMagic(const std::uint8_t* data, std::size_t size) noexcept;
abi_status_t ParseExeHeader(const std::uint8_t* data, std::size_t size,
                            formats_exe_header_t* out) noexcept;
abi_status_t EncodeExeImage(const formats_exe_header_t* header, const std::uint8_t* payload,
                            std::size_t payload_size, std::uint8_t* out_data,
                            std::size_t out_capacity, std::size_t* out_written) noexcept;
abi_status_t ResolveSlice(const std::uint8_t* data, std::size_t size, std::uint32_t ram_address,
                          std::size_t length, std::size_t* out_offset) noexcept;
abi_status_t EncodeOverlayHeader(const formats_exe_overlay_header_t* overlay, std::uint8_t* out,
                                 std::size_t capacity, std::size_t* out_written) noexcept;
abi_status_t ParseOverlayHeader(const std::uint8_t* data, std::size_t size,
                                formats_exe_overlay_header_t* out) noexcept;
} // namespace formats::exe::detail
