#pragma once

#include "formats/text/abi.h"

#include <cstddef>
#include <cstdint>
#include <span>

namespace formats::text::internal
{
struct CodeTag
{
    std::uint8_t code;
    const char* tag;
};

struct PunctEntry
{
    std::uint8_t code;
    const char* utf8;
    std::size_t utf8_len;
};

struct ParsedTag
{
    const char* body = nullptr;
    std::size_t body_len = 0U;
    const char* operand = nullptr;
    std::size_t operand_len = 0U;
    std::size_t end = 0U;
};

inline constexpr std::uint8_t kAsciiSpace = 0x20U;
inline constexpr std::uint8_t kAsciiTilde = 0x7EU;
inline constexpr char kOpenBrace = '{';
inline constexpr char kCloseBrace = '}';
inline constexpr char kColon = ':';
inline constexpr std::uint8_t kNibbleShift = 4U;
inline constexpr std::uint8_t kNibbleMask = 0x0FU;

inline bool header_ok(const abi_header_t* header, std::size_t minimum_size) noexcept
{
    return abi_header_compatible(header, FORMATS_TEXT_API_VERSION,
                                 static_cast<std::uint32_t>(minimum_size)) != 0;
}

inline void stamp_header(abi_header_t* header, std::size_t struct_size) noexcept
{
    header->abi_version = FORMATS_TEXT_API_VERSION;
    header->struct_size = static_cast<std::uint32_t>(struct_size);
}

inline bool valid_encoding(std::uint32_t encoding) noexcept
{
    return encoding == FORMATS_TEXT_ENCODING_MESSAGE || encoding == FORMATS_TEXT_ENCODING_NAME ||
           encoding == FORMATS_TEXT_ENCODING_ASCII;
}

std::span<const PunctEntry> punctuation_table() noexcept;
std::span<const CodeTag> singles_for(std::uint32_t encoding) noexcept;
std::span<const CodeTag> operands_for(std::uint32_t encoding) noexcept;
const char* tag_for(std::span<const CodeTag> table, std::uint8_t code) noexcept;
bool code_for(std::span<const CodeTag> table, const char* body, std::size_t body_len,
              std::uint8_t* out_code) noexcept;
bool is_ascii_alnum(std::uint8_t c) noexcept;
char hex_digit(std::uint8_t nibble) noexcept;
bool try_read_tag(const char* utf8, std::size_t utf8_size, std::size_t at, ParsedTag* out) noexcept;
bool parse_hex_byte(const char* hex, std::size_t len, std::uint8_t* out) noexcept;

abi_status_t decode_bytes(std::uint32_t encoding, const std::uint8_t* raw, std::size_t raw_size,
                          char* out_utf8, std::size_t out_capacity,
                          std::size_t* bytes_written) noexcept;

abi_status_t encode_utf8(std::uint32_t encoding, const char* utf8, std::size_t utf8_size,
                         std::uint8_t* out_raw, std::size_t out_capacity,
                         std::size_t* bytes_written) noexcept;
} // namespace formats::text::internal
