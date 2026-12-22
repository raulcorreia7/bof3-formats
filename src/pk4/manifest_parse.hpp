#pragma once

#include <cstddef>
#include <cstdint>
#include <cstring>

namespace formats::pk4::detail
{
constexpr char kManifestAsciiSpace = 0x20;
constexpr char kManifestAsciiDel = 0x7F;
constexpr std::uint32_t kMaxSchemaDigitsValue = 999999U;

inline void trim_range(const char* s, std::size_t& begin, std::size_t& end) noexcept
{
    while (begin < end && (s[begin] == ' ' || s[begin] == '\t' || s[begin] == '\r'))
    {
        ++begin;
    }
    while (end > begin && (s[end - 1U] == ' ' || s[end - 1U] == '\t' || s[end - 1U] == '\r'))
    {
        --end;
    }
}

inline bool is_kebab_case(const char* s, std::size_t len, std::size_t max_len) noexcept
{
    if (len == 0U || len > max_len || s[0] == '-' || s[len - 1U] == '-')
    {
        return false;
    }
    bool prev_dash = false;
    for (std::size_t i = 0U; i < len; ++i)
    {
        const char ch = s[i];
        const bool alnum_lower = (ch >= 'a' && ch <= 'z') || (ch >= '0' && ch <= '9');
        if (ch == '-')
        {
            if (prev_dash) return false;
            prev_dash = true;
        }
        else if (alnum_lower)
        {
            prev_dash = false;
        }
        else
        {
            return false;
        }
    }
    return true;
}

inline bool is_safe_token(const char* s, std::size_t len, std::size_t max_len) noexcept
{
    if (len == 0U || len > max_len) return false;
    for (std::size_t i = 0U; i < len; ++i)
    {
        const unsigned char c = static_cast<unsigned char>(s[i]);
        if (c <= static_cast<unsigned char>(kManifestAsciiSpace) ||
            c >= static_cast<unsigned char>(kManifestAsciiDel) || s[i] == '\\')
        {
            return false;
        }
        if (i + 1U < len && s[i] == '.' && s[i + 1U] == '.') return false;
    }
    return true;
}

inline bool is_safe_text(const char* s, std::size_t len, std::size_t max_len) noexcept
{
    if (len == 0U || len > max_len) return false;
    bool has_non_space = false;
    for (std::size_t i = 0U; i < len; ++i)
    {
        const unsigned char c = static_cast<unsigned char>(s[i]);
        if (c < static_cast<unsigned char>(kManifestAsciiSpace) ||
            c == static_cast<unsigned char>(kManifestAsciiDel))
        {
            return false;
        }
        if (s[i] != ' ' && s[i] != '\t') has_non_space = true;
    }
    return has_non_space;
}

inline bool key_eq(const char* s, std::size_t len, const char* expected) noexcept
{
    const std::size_t elen = std::strlen(expected);
    return len == elen && std::memcmp(s, expected, elen) == 0;
}

inline bool parse_quoted_value(const char* line, std::size_t begin, std::size_t end, char* out,
                               std::size_t out_cap, std::size_t& out_len) noexcept
{
    if (begin >= end || line[begin] != '"') return false;
    std::size_t i = begin + 1U;
    out_len = 0U;
    while (i < end)
    {
        const char ch = line[i++];
        if (ch == '"')
        {
            while (i < end && (line[i] == ' ' || line[i] == '\t' || line[i] == '\r')) ++i;
            if (i < end && line[i] != '#') return false;
            out[out_len] = '\0';
            return true;
        }
        if (ch == '\\')
        {
            if (i >= end) return false;
            const char esc = line[i++];
            char decoded = '\0';
            if (esc == '"' || esc == '\\')
                decoded = esc;
            else if (esc == 'n')
                decoded = '\n';
            else if (esc == 't')
                decoded = '\t';
            else
                return false;
            if (out_len >= out_cap) return false;
            out[out_len++] = decoded;
            continue;
        }
        if (out_len >= out_cap) return false;
        out[out_len++] = ch;
    }
    return false;
}

inline bool parse_uint_value(const char* line, std::size_t begin, std::size_t end,
                             std::uint32_t& out) noexcept
{
    if (begin >= end) return false;
    std::size_t i = begin;
    std::uint32_t value = 0U;
    bool has_digit = false;
    while (i < end && line[i] >= '0' && line[i] <= '9')
    {
        has_digit = true;
        if (value > kMaxSchemaDigitsValue) return false;
        value = (value * 10U) + static_cast<std::uint32_t>(line[i] - '0');
        ++i;
    }
    if (!has_digit) return false;
    while (i < end && (line[i] == ' ' || line[i] == '\t' || line[i] == '\r')) ++i;
    if (i < end && line[i] != '#') return false;
    out = value;
    return true;
}
} // namespace formats::pk4::detail
