#include "zip_common.hpp"

#include <array>

namespace formats::pk4::detail
{
abi_status_t build_archive_impl(const formats_pk4_build_request_t* req,
                                formats_pk4_build_result_t* res) noexcept
{
    if (req->entry_count > FORMATS_PK4_MAX_ENTRIES ||
        (req->entry_count > 0U && req->entries == nullptr))
    {
        return ABI_STATUS_INVALID_ARGUMENT;
    }
    std::array<std::uint16_t, FORMATS_PK4_MAX_ENTRIES> order{};
    for (std::size_t i = 0U; i < req->entry_count; ++i)
    {
        const auto& e = req->entries[i];
        if (!is_safe_posix_path(e.path, e.path_size) || (e.data_size > 0U && e.data == nullptr))
        {
            return ABI_STATUS_INVALID_ARGUMENT;
        }
        order[i] = static_cast<std::uint16_t>(i);
    }
    // Insertion sort yields deterministic lexicographical POSIX ordering.
    for (std::size_t i = 1U; i < req->entry_count; ++i)
    {
        const std::uint16_t key = order[i];
        std::size_t j = i;
        while (j > 0U &&
               compare_bytes(req->entries[order[j - 1U]].path, req->entries[order[j - 1U]].path_size,
                             req->entries[key].path, req->entries[key].path_size) > 0)
        {
            order[j] = order[j - 1U];
            --j;
        }
        order[j] = key;
    }
    std::size_t total = kEocdBytes;
    std::size_t cd_size = 0U;
    for (std::size_t i = 0U; i < req->entry_count; ++i)
    {
        const auto& e = req->entries[order[i]];
        if (i > 0U)
        {
            const auto& prev = req->entries[order[i - 1U]];
            if (compare_bytes(prev.path, prev.path_size, e.path, e.path_size) == 0)
            {
                return ABI_STATUS_INVALID_ARGUMENT;
            }
        }
        total += kLfhBytes + e.path_size + e.data_size;
        cd_size += kCdhBytes + e.path_size;
        if (total + cd_size > FORMATS_PK4_MAX_ARCHIVE_BYTES)
        {
            return ABI_STATUS_BUFFER_TOO_SMALL;
        }
    }
    total += cd_size;
    res->required_bytes = total;
    if (req->out_archive == nullptr || req->out_capacity < total)
    {
        return ABI_STATUS_BUFFER_TOO_SMALL;
    }
    std::uint8_t* out = req->out_archive;
    std::size_t cursor = 0U;
    std::array<std::uint32_t, FORMATS_PK4_MAX_ENTRIES> lfh_offsets{};
    std::array<std::uint32_t, FORMATS_PK4_MAX_ENTRIES> crcs{};
    for (std::size_t i = 0U; i < req->entry_count; ++i)
    {
        const auto& e = req->entries[order[i]];
        const std::uint32_t crc = crc32_compute(e.data, e.data_size);
        lfh_offsets[i] = static_cast<std::uint32_t>(cursor);
        crcs[i] = crc;
        std::memset(out + cursor, 0, kLfhBytes);
        write_le32(out + cursor, kLfhSignature);
        write_le16(out + cursor + 4U, kZipVersionNeeded);
        write_le16(out + cursor + 8U, kZipMethodStored);
        write_le16(out + cursor + 10U, FORMATS_PK4_DOS_TIME_FIXED);
        write_le16(out + cursor + 12U, FORMATS_PK4_DOS_DATE_FIXED);
        write_le32(out + cursor + 14U, crc);
        write_le32(out + cursor + 18U, static_cast<std::uint32_t>(e.data_size));
        write_le32(out + cursor + 22U, static_cast<std::uint32_t>(e.data_size));
        write_le16(out + cursor + 26U, static_cast<std::uint16_t>(e.path_size));
        cursor += kLfhBytes;
        std::memcpy(out + cursor, e.path, e.path_size);
        cursor += e.path_size;
        if (e.data_size > 0U)
        {
            std::memcpy(out + cursor, e.data, e.data_size);
            cursor += e.data_size;
        }
    }
    const std::size_t cd_offset = cursor;
    for (std::size_t i = 0U; i < req->entry_count; ++i)
    {
        const auto& e = req->entries[order[i]];
        std::memset(out + cursor, 0, kCdhBytes);
        write_le32(out + cursor, kCdhSignature);
        write_le16(out + cursor + 4U, kZipVersionMadeByUnix);
        write_le16(out + cursor + 6U, kZipVersionNeeded);
        write_le16(out + cursor + 10U, kZipMethodStored);
        write_le16(out + cursor + 12U, FORMATS_PK4_DOS_TIME_FIXED);
        write_le16(out + cursor + 14U, FORMATS_PK4_DOS_DATE_FIXED);
        write_le32(out + cursor + 16U, crcs[i]);
        write_le32(out + cursor + 20U, static_cast<std::uint32_t>(e.data_size));
        write_le32(out + cursor + 24U, static_cast<std::uint32_t>(e.data_size));
        write_le16(out + cursor + 28U, static_cast<std::uint16_t>(e.path_size));
        write_le32(out + cursor + 38U, kZipUnixFileAttr);
        write_le32(out + cursor + 42U, lfh_offsets[i]);
        cursor += kCdhBytes;
        std::memcpy(out + cursor, e.path, e.path_size);
        cursor += e.path_size;
    }
    std::memset(out + cursor, 0, kEocdBytes);
    write_le32(out + cursor, kEocdSignature);
    write_le16(out + cursor + 8U, static_cast<std::uint16_t>(req->entry_count));
    write_le16(out + cursor + 10U, static_cast<std::uint16_t>(req->entry_count));
    write_le32(out + cursor + 12U, static_cast<std::uint32_t>(cd_size));
    write_le32(out + cursor + 16U, static_cast<std::uint32_t>(cd_offset));
    cursor += kEocdBytes;
    res->bytes_written = cursor;
    return ABI_STATUS_OK;
}
} // namespace formats::pk4::detail
