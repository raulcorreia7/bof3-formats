#pragma once

#include "sha256.hpp"

#include <cstddef>
#include <cstdint>
#include <cstring>

namespace formats::pk4::detail
{
constexpr std::uint32_t kLfhSignature = 0x04034B50U;
constexpr std::uint32_t kCdhSignature = 0x02014B50U;
constexpr std::uint32_t kEocdSignature = 0x06054B50U;

constexpr std::size_t kLfhBytes = 30U;
constexpr std::size_t kCdhBytes = 46U;
constexpr std::size_t kEocdBytes = 22U;
constexpr std::uint16_t kZipVersionMadeByUnix = 0x0314U;
constexpr std::uint16_t kZipVersionNeeded = 20U;
constexpr std::uint16_t kZipMethodStored = 0U;
constexpr std::uint32_t kZipUnixFileAttr = 0x81A40000U;
constexpr std::size_t kMaxEocdCommentBytes = 65535U;
constexpr char kAsciiSpace = 0x20;
constexpr char kAsciiDel = 0x7F;

inline char ascii_lower(char ch) noexcept
{
    return (ch >= 'A' && ch <= 'Z') ? static_cast<char>(ch + ('a' - 'A')) : ch;
}

inline bool contains_ci_seq(const char* s, std::size_t len, const char* seq) noexcept
{
    const std::size_t slen = std::strlen(seq);
    if (slen > len)
    {
        return false;
    }
    for (std::size_t i = 0U; i + slen <= len; ++i)
    {
        bool match = true;
        for (std::size_t j = 0U; j < slen; ++j)
        {
            if (ascii_lower(s[i + j]) != seq[j])
            {
                match = false;
                break;
            }
        }
        if (match)
        {
            return true;
        }
    }
    return false;
}

inline bool is_safe_posix_path(const char* path, std::size_t len) noexcept
{
    if (path == nullptr || len == 0U || len > FORMATS_PK4_MAX_PATH_BYTES || path[0] == '/' ||
        path[len - 1U] == '/')
    {
        return false;
    }
    if (contains_ci_seq(path, len, "%2e") || contains_ci_seq(path, len, "%2f") ||
        contains_ci_seq(path, len, "%5c") || contains_ci_seq(path, len, "%00"))
    {
        return false;
    }
    std::size_t seg_start = 0U;
    for (std::size_t i = 0U; i <= len; ++i)
    {
        const bool at_end = (i == len);
        if (!at_end)
        {
            const unsigned char c = static_cast<unsigned char>(path[i]);
            if (c < static_cast<unsigned char>(kAsciiSpace) ||
                c == static_cast<unsigned char>(kAsciiDel) || path[i] == '\\')
            {
                return false;
            }
        }
        if (at_end || path[i] == '/')
        {
            const std::size_t seg_len = i - seg_start;
            if (seg_len == 0U || (seg_len == 1U && path[seg_start] == '.') ||
                (seg_len == 2U && path[seg_start] == '.' && path[seg_start + 1U] == '.'))
            {
                return false;
            }
            seg_start = i + 1U;
        }
    }
    return true;
}

inline int compare_bytes(const char* a, std::size_t alen, const char* b, std::size_t blen) noexcept
{
    const std::size_t min_len = alen < blen ? alen : blen;
    const int cmp = std::memcmp(a, b, min_len);
    if (cmp != 0)
    {
        return cmp;
    }
    if (alen < blen)
    {
        return -1;
    }
    return alen > blen ? 1 : 0;
}
} // namespace formats::pk4::detail
