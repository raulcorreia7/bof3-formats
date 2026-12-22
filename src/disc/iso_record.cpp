#include "internal.hpp"

#include <algorithm>
#include <cstring>

namespace formats::disc::detail
{
namespace
{
constexpr std::size_t kRecMinBytes = 34U;
constexpr std::size_t kRecExtAttrOffset = 1U;
constexpr std::size_t kRecExtentLeOffset = 2U;
constexpr std::size_t kRecExtentBeOffset = 6U;
constexpr std::size_t kRecSizeLeOffset = 10U;
constexpr std::size_t kRecSizeBeOffset = 14U;
constexpr std::size_t kRecFlagsOffset = 25U;
constexpr std::size_t kRecNameLenOffset = 32U;
constexpr std::size_t kRecNameOffset = 33U;
constexpr std::size_t kXaBlockBytes = 14U;
constexpr std::size_t kXaSigOffset = 6U;
constexpr std::size_t kXaFileNumOffset = 8U;

std::string_view NormalizeIsoName(const std::uint8_t* raw, std::size_t len) noexcept
{
    std::string_view sv(reinterpret_cast<const char*>(raw), len);
    const std::size_t semi = sv.find(';');
    if (semi != std::string_view::npos)
    {
        sv = sv.substr(0U, semi);
    }
    while (!sv.empty() && sv.back() == '.')
    {
        sv.remove_suffix(1U);
    }
    return sv;
}
} // namespace

abi_status_t DecodeDirRecord(const std::uint8_t* data, std::size_t size,
                             std::uint32_t& out_len, bool& out_empty,
                             formats_disc_iso_entry_t& entry) noexcept
{
    if (size == 0U || data[0] == 0U)
    {
        out_len = 0U;
        out_empty = true;
        return ABI_STATUS_OK;
    }
    const std::size_t rec_len = data[0];
    if (rec_len < kRecMinBytes || rec_len > size)
    {
        return ABI_STATUS_CORRUPT_DATA;
    }
    const std::size_t name_len = data[kRecNameLenOffset];
    const std::size_t name_end = kRecNameOffset + name_len;
    if (name_end > rec_len)
    {
        return ABI_STATUS_CORRUPT_DATA;
    }
    const std::size_t sys_use = name_end + ((name_len % 2U == 0U) ? 1U : 0U);
    if (sys_use > rec_len)
    {
        return ABI_STATUS_CORRUPT_DATA;
    }
    const std::uint32_t extent_le = ReadLe32(data + kRecExtentLeOffset);
    const std::uint32_t extent_be = ReadBe32(data + kRecExtentBeOffset);
    const std::uint32_t size_le = ReadLe32(data + kRecSizeLeOffset);
    const std::uint32_t size_be = ReadBe32(data + kRecSizeBeOffset);
    if (extent_le != extent_be || size_le != size_be)
    {
        return ABI_STATUS_CORRUPT_DATA;
    }
    entry = formats_disc_iso_entry_t{};
    entry.lba = extent_le;
    entry.size = size_le;
    entry.flags = data[kRecFlagsOffset];
    entry.extended_attributes = data[kRecExtAttrOffset];
    entry.is_directory = (entry.flags & FORMATS_DISC_ISO_FLAG_DIRECTORY) != 0U ? 1U : 0U;

    const std::uint8_t* su = data + sys_use;
    const std::size_t su_len = rec_len - sys_use;
    if (su_len >= kXaBlockBytes && su[kXaSigOffset] == 'X' && su[kXaSigOffset + 1U] == 'A')
    {
        entry.xa.group_id = ReadBe16(su + 0U);
        entry.xa.user_id = ReadBe16(su + 2U);
        entry.xa.attributes = ReadBe16(su + 4U);
        entry.xa.file_number = su[kXaFileNumOffset];
        entry.xa.valid = 1U;
        const auto media = static_cast<std::uint8_t>(entry.xa.attributes >> 8U);
        const bool form2_only =
            (media & FORMATS_DISC_XA_FORM2_BIT) != 0U && (media & FORMATS_DISC_XA_FORM1_BIT) == 0U;
        entry.is_xa_stream = (entry.xa.file_number != 0U || form2_only) ? 1U : 0U;
    }

    const std::string_view name = NormalizeIsoName(data + kRecNameOffset, name_len);
    const std::size_t copy_len = std::min(name.size(), std::size_t{FORMATS_DISC_MAX_NAME_BYTES - 1U});
    if (copy_len > 0U)
    {
        std::memcpy(entry.name, name.data(), copy_len);
    }
    entry.name[copy_len] = '\0';
    entry.name_length = static_cast<std::uint32_t>(copy_len);
    out_len = static_cast<std::uint32_t>(rec_len);
    out_empty = false;
    return ABI_STATUS_OK;
}

abi_status_t ParseDirRecordImpl(const formats_disc_dir_record_request_t* request,
                                formats_disc_dir_record_result_t* result) noexcept
{
    if (request == nullptr || result == nullptr || !RequestValid(&request->header, sizeof(*request)))
    {
        return ABI_STATUS_INVALID_ARGUMENT;
    }
    if (request->data == nullptr || request->data_size == 0U)
    {
        return ABI_STATUS_INVALID_ARGUMENT;
    }
    InitResultHeader(result);
    bool empty = false;
    const abi_status_t st = DecodeDirRecord(request->data, request->data_size,
                                            result->record_length, empty, result->entry);
    if (st != ABI_STATUS_OK)
    {
        return st;
    }
    result->empty = empty ? 1U : 0U;
    return ABI_STATUS_OK;
}
} // namespace formats::disc::detail
