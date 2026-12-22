#include "text_internal.hpp"

#include <array>
#include <cstring>

namespace formats::text::internal
{
namespace
{
constexpr std::uint8_t kDigit0 = 0x30U;
constexpr std::uint8_t kDigit9 = 0x39U;
constexpr std::uint8_t kUpperA = 0x41U;
constexpr std::uint8_t kUpperZ = 0x5AU;
constexpr std::uint8_t kLowerA = 0x61U;
constexpr std::uint8_t kLowerZ = 0x7AU;
constexpr std::uint32_t kMaxByte = 0xFFU;
constexpr char kHexDigits[] = "0123456789abcdef";

constexpr std::array<PunctEntry, 12> kPunctuation = {{
    {0x3AU, "(", 1U},
    {0x3BU, ")", 1U},
    {0x3CU, ",", 1U},
    {0x3DU, "-", 1U},
    {0x3EU, ".", 1U},
    {0x5CU, "?", 1U},
    {0x5DU, "!", 1U},
    {0x8BU, "+", 1U},
    {0x8DU, "\xEF\xBC\x8C", 3U},
    {0x8EU, "'", 1U},
    {0x8FU, "\xEF\xBC\x9A", 3U},
    {0xFFU, " ", 1U},
}};

constexpr std::array<CodeTag, 13> kMessageSingle = {{
    {0x00U, "END"},     {0x01U, "NEWLINE"}, {0x02U, "PAGE"},    {0x03U, "GOTO"},
    {0x06U, "NOCOLOR"}, {0x09U, "NOP09"},   {0x0BU, "GAP"},     {0x0DU, "NOP0D"},
    {0x0EU, "NOP0E"},   {0x0FU, "STYLE0F"}, {0x10U, "STYLE10"}, {0x11U, "WAIT"},
    {0x90U, "BACKSPACE"},
}};

constexpr std::array<CodeTag, 1> kNameSingle = {{{0x00U, "END"}}};

constexpr std::array<CodeTag, 4> kAsciiSingle = {{
    {0x00U, "END"},
    {0x09U, "TAB"},
    {0x0AU, "NEWLINE"},
    {0x0DU, "CR"},
}};

constexpr std::array<CodeTag, 11> kOperandCodes = {{
    {0x04U, "INSERT"}, {0x05U, "COLOR"},  {0x07U, "VAR"},    {0x08U, "LINK"},
    {0x0AU, "SE"},     {0x0CU, "BOX"},    {0x12U, "SKIP12"}, {0x13U, "SKIP13"},
    {0x14U, "CHOICE"}, {0x15U, "NUM"},    {0x16U, "BOXEND"},
}};

bool is_ascii_upper(char c) noexcept { return c >= 'A' && c <= 'Z'; }
bool is_ascii_digit(char c) noexcept { return c >= '0' && c <= '9'; }

int hex_value(char c) noexcept
{
    if (c >= '0' && c <= '9')
    {
        return c - '0';
    }
    if (c >= 'a' && c <= 'f')
    {
        return 10 + (c - 'a');
    }
    if (c >= 'A' && c <= 'F')
    {
        return 10 + (c - 'A');
    }
    return -1;
}
} // namespace

std::span<const PunctEntry> punctuation_table() noexcept { return kPunctuation; }

std::span<const CodeTag> singles_for(std::uint32_t encoding) noexcept
{
    if (encoding == FORMATS_TEXT_ENCODING_MESSAGE)
    {
        return kMessageSingle;
    }
    if (encoding == FORMATS_TEXT_ENCODING_NAME)
    {
        return kNameSingle;
    }
    return kAsciiSingle;
}

std::span<const CodeTag> operands_for(std::uint32_t encoding) noexcept
{
    return (encoding == FORMATS_TEXT_ENCODING_ASCII) ? std::span<const CodeTag>{}
                                                     : std::span<const CodeTag>{kOperandCodes};
}

const char* tag_for(std::span<const CodeTag> table, std::uint8_t code) noexcept
{
    for (const auto& entry : table)
    {
        if (entry.code == code)
        {
            return entry.tag;
        }
    }
    return nullptr;
}

bool code_for(std::span<const CodeTag> table, const char* body, std::size_t body_len,
              std::uint8_t* out_code) noexcept
{
    for (const auto& entry : table)
    {
        if (std::strlen(entry.tag) == body_len && std::memcmp(entry.tag, body, body_len) == 0)
        {
            *out_code = entry.code;
            return true;
        }
    }
    return false;
}

bool is_ascii_alnum(std::uint8_t c) noexcept
{
    return (c >= kDigit0 && c <= kDigit9) || (c >= kUpperA && c <= kUpperZ) ||
           (c >= kLowerA && c <= kLowerZ);
}

char hex_digit(std::uint8_t nibble) noexcept { return kHexDigits[nibble & kNibbleMask]; }

bool try_read_tag(const char* utf8, std::size_t utf8_size, std::size_t at, ParsedTag* out) noexcept
{
    std::size_t end = at + 1U;
    if (end >= utf8_size || !is_ascii_upper(utf8[end]))
    {
        return false;
    }
    const std::size_t body_start = end;
    while (end < utf8_size && (is_ascii_upper(utf8[end]) || is_ascii_digit(utf8[end])))
    {
        ++end;
    }
    ParsedTag tag{utf8 + body_start, end - body_start, nullptr, 0U, 0U};
    if (end < utf8_size && utf8[end] == kColon)
    {
        const std::size_t op_start = end + 1U;
        end = op_start;
        while (end < utf8_size && hex_value(utf8[end]) >= 0)
        {
            ++end;
        }
        if (end == op_start)
        {
            return false;
        }
        tag.operand = utf8 + op_start;
        tag.operand_len = end - op_start;
    }
    if (end >= utf8_size || utf8[end] != kCloseBrace)
    {
        return false;
    }
    tag.end = end + 1U;
    *out = tag;
    return true;
}

bool parse_hex_byte(const char* hex, std::size_t len, std::uint8_t* out) noexcept
{
    std::uint32_t value = 0U;
    for (std::size_t i = 0U; i < len; ++i)
    {
        const int digit = hex_value(hex[i]);
        if (digit < 0)
        {
            return false;
        }
        value = (value << kNibbleShift) | static_cast<std::uint32_t>(digit);
        if (value > kMaxByte)
        {
            return false;
        }
    }
    *out = static_cast<std::uint8_t>(value);
    return true;
}
} // namespace formats::text::internal
