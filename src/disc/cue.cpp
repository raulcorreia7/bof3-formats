#include "internal.hpp"

#include <algorithm>
#include <cstring>
#include <string_view>

namespace formats::disc::detail
{
namespace
{
bool IsSpace(char ch) noexcept
{
    return ch == ' ' || ch == '\t' || ch == '\r' || ch == '\n';
}

std::string_view Trim(std::string_view sv) noexcept
{
    while (!sv.empty() && IsSpace(sv.front()))
    {
        sv.remove_prefix(1U);
    }
    while (!sv.empty() && IsSpace(sv.back()))
    {
        sv.remove_suffix(1U);
    }
    return sv;
}

void SplitWord(std::string_view sv, std::string_view& word, std::string_view& rest) noexcept
{
    sv = Trim(sv);
    std::size_t i = 0U;
    while (i < sv.size() && !IsSpace(sv[i]))
    {
        ++i;
    }
    word = sv.substr(0U, i);
    rest = Trim(sv.substr(i));
}

bool ParseUint(std::string_view sv, std::uint32_t& out) noexcept
{
    if (sv.empty())
    {
        return false;
    }
    std::uint64_t value = 0U;
    for (char ch : sv)
    {
        if (ch < '0' || ch > '9')
        {
            return false;
        }
        value = (value * 10U) + static_cast<std::uint64_t>(ch - '0');
        if (value > UINT32_MAX)
        {
            return false;
        }
    }
    out = static_cast<std::uint32_t>(value);
    return true;
}

bool ParseTimecode(std::string_view sv, std::uint32_t& out_sectors) noexcept
{
    const std::size_t c1 = sv.find(':');
    if (c1 == std::string_view::npos)
    {
        return false;
    }
    const std::size_t c2 = sv.find(':', c1 + 1U);
    if (c2 == std::string_view::npos || sv.find(':', c2 + 1U) != std::string_view::npos)
    {
        return false;
    }
    std::uint32_t m = 0U;
    std::uint32_t s = 0U;
    std::uint32_t f = 0U;
    if (!ParseUint(sv.substr(0U, c1), m) ||
        !ParseUint(sv.substr(c1 + 1U, c2 - c1 - 1U), s) ||
        !ParseUint(sv.substr(c2 + 1U), f))
    {
        return false;
    }
    if (s >= FORMATS_DISC_SECONDS_PER_MINUTE || f >= FORMATS_DISC_SECTORS_PER_SECOND)
    {
        return false;
    }
    const std::uint64_t total =
        ((static_cast<std::uint64_t>(m) * FORMATS_DISC_SECONDS_PER_MINUTE) + s) *
            FORMATS_DISC_SECTORS_PER_SECOND +
        f;
    if (total > UINT32_MAX)
    {
        return false;
    }
    out_sectors = static_cast<std::uint32_t>(total);
    return true;
}

bool ParseFileName(std::string_view rest, std::string_view& out_name) noexcept
{
    rest = Trim(rest);
    if (rest.empty())
    {
        return false;
    }
    if (rest.front() == '"')
    {
        const std::size_t end = rest.find('"', 1U);
        if (end == std::string_view::npos || end == 1U)
        {
            return false;
        }
        out_name = rest.substr(1U, end - 1U);
        return true;
    }
    std::string_view tail{};
    SplitWord(rest, out_name, tail);
    return !out_name.empty();
}

bool ParseTrackMode(std::string_view mode_str, std::uint8_t& out_mode) noexcept
{
    struct ModeEntry { const char* name; std::uint8_t code; };
    constexpr ModeEntry kModes[] = {
        {"AUDIO", FORMATS_DISC_TRACK_AUDIO},
        {"MODE1/2048", FORMATS_DISC_TRACK_MODE1_2048},
        {"MODE1/2352", FORMATS_DISC_TRACK_MODE1_2352},
        {"MODE2/2336", FORMATS_DISC_TRACK_MODE2_2336},
        {"MODE2/2352", FORMATS_DISC_TRACK_MODE2_2352},
    };
    for (const auto& entry : kModes)
    {
        if (AsciiEqIgnoreCase(mode_str, entry.name))
        {
            out_mode = entry.code;
            return true;
        }
    }
    return false;
}
} // namespace

abi_status_t ParseCueImpl(const formats_disc_cue_parse_request_t* request,
                          formats_disc_cue_parse_result_t* result) noexcept
{
    if (request == nullptr || result == nullptr || !RequestValid(&request->header, sizeof(*request)))
    {
        return ABI_STATUS_INVALID_ARGUMENT;
    }
    if ((request->text == nullptr && request->text_size > 0U) ||
        (request->tracks == nullptr && request->track_capacity > 0U))
    {
        return ABI_STATUS_INVALID_ARGUMENT;
    }
    std::string_view remaining(request->text != nullptr ? request->text : "", request->text_size);
    std::string_view current_file{};
    std::uint32_t track_count = 0U;
    std::uint32_t tracks_written = 0U;
    bool have_track = false;
    bool current_has_index01 = false;
    formats_disc_cue_track_t current_track{};
    constexpr std::uint32_t kMaxTrackNumber = 99U;

    auto commit_track = [&]() noexcept -> abi_status_t {
        if (!have_track)
        {
            return ABI_STATUS_OK;
        }
        if (!current_has_index01)
        {
            return ABI_STATUS_CORRUPT_DATA;
        }
        if (tracks_written < request->track_capacity)
        {
            request->tracks[tracks_written++] = current_track;
        }
        ++track_count;
        have_track = false;
        current_has_index01 = false;
        return ABI_STATUS_OK;
    };

    while (!remaining.empty())
    {
        const std::size_t nl = remaining.find('\n');
        const std::string_view raw_line =
            nl == std::string_view::npos ? remaining : remaining.substr(0U, nl);
        remaining = nl == std::string_view::npos ? std::string_view{} : remaining.substr(nl + 1U);
        const std::string_view line = Trim(raw_line);
        if (line.empty())
        {
            continue;
        }
        std::string_view cmd{};
        std::string_view rest{};
        SplitWord(line, cmd, rest);
        if (AsciiEqIgnoreCase(cmd, "REM"))
        {
            continue;
        }
        if (AsciiEqIgnoreCase(cmd, "FILE"))
        {
            if (!ParseFileName(rest, current_file))
            {
                return ABI_STATUS_CORRUPT_DATA;
            }
        }
        else if (AsciiEqIgnoreCase(cmd, "TRACK"))
        {
            if (current_file.empty())
            {
                return ABI_STATUS_CORRUPT_DATA;
            }
            const abi_status_t st = commit_track();
            if (st != ABI_STATUS_OK)
            {
                return st;
            }
            std::string_view num_str{};
            std::string_view mode_str{};
            SplitWord(rest, num_str, mode_str);
            std::uint32_t track_num = 0U;
            std::uint8_t mode = 0U;
            if (!ParseUint(num_str, track_num) || track_num == 0U || track_num > kMaxTrackNumber ||
                !ParseTrackMode(mode_str, mode))
            {
                return ABI_STATUS_CORRUPT_DATA;
            }
            current_track = formats_disc_cue_track_t{};
            current_track.number = static_cast<std::uint8_t>(track_num);
            current_track.mode = mode;
            const std::size_t copy_len =
                std::min(current_file.size(), std::size_t{FORMATS_DISC_MAX_FILE_BYTES - 1U});
            std::memcpy(current_track.file, current_file.data(), copy_len);
            current_track.file[copy_len] = '\0';
            have_track = true;
            current_has_index01 = false;
        }
        else if (AsciiEqIgnoreCase(cmd, "INDEX"))
        {
            if (!have_track)
            {
                return ABI_STATUS_CORRUPT_DATA;
            }
            std::string_view idx_str{};
            std::string_view tc_str{};
            SplitWord(rest, idx_str, tc_str);
            std::uint32_t sector = 0U;
            if (!ParseTimecode(tc_str, sector))
            {
                return ABI_STATUS_CORRUPT_DATA;
            }
            if (idx_str == "00")
            {
                current_track.has_index00 = 1U;
                current_track.index00 = sector;
            }
            else if (idx_str == "01")
            {
                current_has_index01 = true;
                current_track.index01 = sector;
            }
        }
        else if (AsciiEqIgnoreCase(cmd, "PREGAP"))
        {
            if (!have_track)
            {
                return ABI_STATUS_CORRUPT_DATA;
            }
            std::uint32_t sector = 0U;
            if (!ParseTimecode(rest, sector))
            {
                return ABI_STATUS_CORRUPT_DATA;
            }
            current_track.has_pregap = 1U;
            current_track.pregap = sector;
        }
    }
    const abi_status_t final_st = commit_track();
    if (final_st != ABI_STATUS_OK)
    {
        return final_st;
    }
    if (track_count == 0U)
    {
        return ABI_STATUS_CORRUPT_DATA;
    }
    InitResultHeader(result);
    result->track_count = track_count;
    result->tracks_written = tracks_written;
    return ABI_STATUS_OK;
}
} // namespace formats::disc::detail
