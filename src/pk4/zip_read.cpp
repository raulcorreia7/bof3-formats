#include "zip_common.hpp"

namespace formats::pk4::detail
{
namespace
{
struct ParsedEocd
{
    std::uint16_t entry_count = 0U;
    std::uint32_t cd_size = 0U;
    std::uint32_t cd_offset = 0U;
};

abi_status_t parse_eocd(const std::uint8_t* archive, std::size_t size, ParsedEocd& out) noexcept
{
    if (archive == nullptr || size < kEocdBytes || size > FORMATS_PK4_MAX_ARCHIVE_BYTES)
    {
        return ABI_STATUS_CORRUPT_DATA;
    }
    const std::size_t max_back = size < (kEocdBytes + kMaxEocdCommentBytes)
                                     ? size - kEocdBytes
                                     : kMaxEocdCommentBytes;
    for (std::size_t back = 0U; back <= max_back; ++back)
    {
        const std::size_t pos = size - kEocdBytes - back;
        if (read_le32(archive + pos) != kEocdSignature)
        {
            continue;
        }
        const std::uint16_t disk_num = read_le16(archive + pos + 4U);
        const std::uint16_t cd_disk = read_le16(archive + pos + 6U);
        const std::uint16_t disk_entries = read_le16(archive + pos + 8U);
        const std::uint16_t total_entries = read_le16(archive + pos + 10U);
        const std::uint32_t cd_size = read_le32(archive + pos + 12U);
        const std::uint32_t cd_offset = read_le32(archive + pos + 16U);
        const std::uint16_t comment_len = read_le16(archive + pos + 20U);
        if (pos + kEocdBytes + comment_len != size || disk_num != 0U || cd_disk != 0U ||
            disk_entries != total_entries || total_entries > FORMATS_PK4_MAX_ENTRIES ||
            static_cast<std::size_t>(cd_offset) + static_cast<std::size_t>(cd_size) > pos)
        {
            return ABI_STATUS_CORRUPT_DATA;
        }
        out = ParsedEocd{total_entries, cd_size, cd_offset};
        return ABI_STATUS_OK;
    }
    return ABI_STATUS_CORRUPT_DATA;
}

abi_status_t parse_cd_entry(const std::uint8_t* archive, std::size_t archive_size,
                            std::size_t& cd_pos, std::size_t cd_end,
                            formats_pk4_entry_info_t& info) noexcept
{
    if (cd_pos + kCdhBytes > cd_end || read_le32(archive + cd_pos) != kCdhSignature)
    {
        return ABI_STATUS_CORRUPT_DATA;
    }
    const std::uint16_t method = read_le16(archive + cd_pos + 10U);
    const std::uint32_t crc = read_le32(archive + cd_pos + 16U);
    const std::uint32_t comp_size = read_le32(archive + cd_pos + 20U);
    const std::uint32_t uncomp_size = read_le32(archive + cd_pos + 24U);
    const std::uint16_t name_len = read_le16(archive + cd_pos + 28U);
    const std::uint16_t extra_len = read_le16(archive + cd_pos + 30U);
    const std::uint16_t comment_len = read_le16(archive + cd_pos + 32U);
    const std::uint32_t lfh_offset = read_le32(archive + cd_pos + 42U);
    if (method != kZipMethodStored || comp_size != uncomp_size)
    {
        return ABI_STATUS_UNSUPPORTED;
    }
    const std::size_t next_cd = cd_pos + kCdhBytes + name_len + extra_len + comment_len;
    if (next_cd > cd_end)
    {
        return ABI_STATUS_CORRUPT_DATA;
    }
    const char* name_ptr = reinterpret_cast<const char*>(archive + cd_pos + kCdhBytes);
    if (!is_safe_posix_path(name_ptr, name_len))
    {
        return ABI_STATUS_CORRUPT_DATA;
    }
    if (static_cast<std::size_t>(lfh_offset) + kLfhBytes > archive_size ||
        read_le32(archive + lfh_offset) != kLfhSignature)
    {
        return ABI_STATUS_CORRUPT_DATA;
    }
    const std::uint16_t lfh_method = read_le16(archive + lfh_offset + 8U);
    const std::uint16_t lfh_name_len = read_le16(archive + lfh_offset + 26U);
    const std::uint16_t lfh_extra_len = read_le16(archive + lfh_offset + 28U);
    const std::size_t data_offset =
        static_cast<std::size_t>(lfh_offset) + kLfhBytes + lfh_name_len + lfh_extra_len;
    if (lfh_method != kZipMethodStored || lfh_name_len != name_len ||
        data_offset + comp_size > archive_size ||
        std::memcmp(archive + lfh_offset + kLfhBytes, name_ptr, name_len) != 0 ||
        crc32_compute(archive + data_offset, comp_size) != crc)
    {
        return ABI_STATUS_CORRUPT_DATA;
    }
    info = formats_pk4_entry_info_t{};
    info.data_offset = static_cast<std::uint32_t>(data_offset);
    info.data_size = comp_size;
    info.crc32 = crc;
    info.path_length = name_len;
    std::memcpy(info.path, name_ptr, name_len);
    info.path[name_len] = '\0';
    cd_pos = next_cd;
    return ABI_STATUS_OK;
}

bool has_duplicate_entry(const std::uint8_t* archive, std::size_t cd_start, std::size_t cd_end,
                         const char* name, std::size_t name_len, std::size_t self_pos) noexcept
{
    std::size_t pos = cd_start;
    while (pos < self_pos && pos + kCdhBytes <= cd_end)
    {
        const std::uint16_t n = read_le16(archive + pos + 28U);
        const std::uint16_t e = read_le16(archive + pos + 30U);
        const std::uint16_t c = read_le16(archive + pos + 32U);
        if (n == name_len && std::memcmp(archive + pos + kCdhBytes, name, name_len) == 0)
        {
            return true;
        }
        pos += kCdhBytes + n + e + c;
    }
    return false;
}
} // namespace

abi_status_t index_archive_impl(const formats_pk4_index_request_t* req,
                                formats_pk4_index_result_t* res) noexcept
{
    ParsedEocd eocd{};
    const abi_status_t st = parse_eocd(req->archive, req->archive_size, eocd);
    if (st != ABI_STATUS_OK) return st;
    const std::size_t cd_start = eocd.cd_offset;
    const std::size_t cd_end = cd_start + eocd.cd_size;
    std::size_t cd_pos = cd_start;
    std::size_t written = 0U;
    for (std::size_t i = 0U; i < eocd.entry_count; ++i)
    {
        const std::size_t self_pos = cd_pos;
        formats_pk4_entry_info_t info{};
        const abi_status_t est =
            parse_cd_entry(req->archive, req->archive_size, cd_pos, cd_end, info);
        if (est != ABI_STATUS_OK) return est;
        if (has_duplicate_entry(req->archive, cd_start, cd_end, info.path, info.path_length,
                                self_pos))
        {
            return ABI_STATUS_CORRUPT_DATA;
        }
        if (req->out_entries != nullptr && written < req->out_entry_capacity)
        {
            req->out_entries[written++] = info;
        }
    }
    res->total_entries = eocd.entry_count;
    res->entry_count = written;
    if (req->out_entries != nullptr && req->out_entry_capacity < eocd.entry_count)
    {
        return ABI_STATUS_BUFFER_TOO_SMALL;
    }
    return ABI_STATUS_OK;
}

abi_status_t extract_entry_impl(const formats_pk4_extract_request_t* req,
                                formats_pk4_extract_result_t* res) noexcept
{
    if (!is_safe_posix_path(req->path, req->path_size)) return ABI_STATUS_INVALID_ARGUMENT;
    ParsedEocd eocd{};
    const abi_status_t st = parse_eocd(req->archive, req->archive_size, eocd);
    if (st != ABI_STATUS_OK) return st;
    const std::size_t cd_start = eocd.cd_offset;
    const std::size_t cd_end = cd_start + eocd.cd_size;
    std::size_t cd_pos = cd_start;
    for (std::size_t i = 0U; i < eocd.entry_count; ++i)
    {
        formats_pk4_entry_info_t info{};
        const abi_status_t est =
            parse_cd_entry(req->archive, req->archive_size, cd_pos, cd_end, info);
        if (est != ABI_STATUS_OK) return est;
        if (info.path_length == req->path_size &&
            std::memcmp(info.path, req->path, req->path_size) == 0)
        {
            res->required_bytes = info.data_size;
            if (req->out_data == nullptr || req->out_capacity < info.data_size)
            {
                return ABI_STATUS_BUFFER_TOO_SMALL;
            }
            if (info.data_size > 0U)
            {
                std::memcpy(req->out_data, req->archive + info.data_offset, info.data_size);
            }
            res->bytes_written = info.data_size;
            return ABI_STATUS_OK;
        }
    }
    return ABI_STATUS_NOT_FOUND;
}
} // namespace formats::pk4::detail
