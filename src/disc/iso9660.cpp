#include "internal.hpp"

#include <cstring>

namespace formats::disc::detail
{
namespace
{
constexpr std::uint8_t kPvdTypePrimary = 1U;
constexpr std::uint8_t kPvdVersion = 1U;
constexpr char kPvdIdent[5] = {'C', 'D', '0', '0', '1'};
constexpr std::size_t kPvdSystemIdOffset = 8U;
constexpr std::size_t kPvdVolumeIdOffset = 40U;
constexpr std::size_t kPvdVolumeSpaceOffset = 80U;
constexpr std::size_t kPvdLogicalBlockSizeOffset = 128U;

bool IsPvdBytes(const std::uint8_t* sector) noexcept
{
    return sector[0] == kPvdTypePrimary && std::memcmp(sector + 1U, kPvdIdent, 5U) == 0 &&
           sector[6] == kPvdVersion;
}

const std::uint8_t* SectorUserData(const std::uint8_t* image, std::size_t image_size,
                                   std::uint32_t lba, bool is_raw) noexcept
{
    const std::size_t stride = is_raw ? FORMATS_DISC_RAW_SECTOR_BYTES : FORMATS_DISC_ISO_SECTOR_BYTES;
    const std::size_t data_off = is_raw ? FORMATS_DISC_RAW_FORM1_DATA_OFFSET : 0U;
    const std::size_t base = static_cast<std::size_t>(lba) * stride;
    if (base > image_size || stride > image_size - base)
    {
        return nullptr;
    }
    return image + base + data_off;
}

bool DetectImageLayout(const std::uint8_t* image, std::size_t image_size, bool& is_raw) noexcept
{
    const std::uint8_t* raw = SectorUserData(image, image_size, FORMATS_DISC_PVD_SECTOR, true);
    if (raw != nullptr && IsPvdBytes(raw))
    {
        is_raw = true;
        return true;
    }
    const std::uint8_t* iso = SectorUserData(image, image_size, FORMATS_DISC_PVD_SECTOR, false);
    if (iso != nullptr && IsPvdBytes(iso))
    {
        is_raw = false;
        return true;
    }
    return false;
}

void CopyTrimmedAscii(const std::uint8_t* src, std::size_t len, char* dst) noexcept
{
    std::size_t end = len;
    while (end > 0U && (src[end - 1U] == ' ' || src[end - 1U] == '\0'))
    {
        --end;
    }
    std::memcpy(dst, src, end);
    dst[end] = '\0';
}
} // namespace

abi_status_t ParsePvdImpl(const formats_disc_pvd_request_t* request,
                          formats_disc_pvd_result_t* result) noexcept
{
    if (request == nullptr || result == nullptr || !RequestValid(&request->header, sizeof(*request)))
    {
        return ABI_STATUS_INVALID_ARGUMENT;
    }
    if (request->data == nullptr || request->data_size < FORMATS_DISC_ISO_SECTOR_BYTES)
    {
        return ABI_STATUS_INVALID_ARGUMENT;
    }
    const std::uint8_t* pvd = request->data;
    bool is_raw = false;
    if (!IsPvdBytes(pvd))
    {
        if (!DetectImageLayout(request->data, request->data_size, is_raw))
        {
            return ABI_STATUS_CORRUPT_DATA;
        }
        pvd = SectorUserData(request->data, request->data_size, FORMATS_DISC_PVD_SECTOR, is_raw);
    }
    InitResultHeader(result);
    result->is_raw_image = is_raw ? 1U : 0U;
    result->volume_space_size = ReadLe32(pvd + kPvdVolumeSpaceOffset);
    result->logical_block_size = ReadLe16(pvd + kPvdLogicalBlockSizeOffset);
    CopyTrimmedAscii(pvd + kPvdSystemIdOffset, FORMATS_DISC_SYSTEM_ID_BYTES, result->system_id);
    CopyTrimmedAscii(pvd + kPvdVolumeIdOffset, FORMATS_DISC_VOLUME_ID_BYTES, result->volume_id);
    std::uint32_t root_len = 0U;
    bool empty = false;
    const abi_status_t st = DecodeDirRecord(pvd + FORMATS_DISC_PVD_ROOT_RECORD_OFFSET,
                                            FORMATS_DISC_ISO_SECTOR_BYTES -
                                                FORMATS_DISC_PVD_ROOT_RECORD_OFFSET,
                                            root_len, empty, result->root);
    return (st != ABI_STATUS_OK || empty) ? ABI_STATUS_CORRUPT_DATA : ABI_STATUS_OK;
}

abi_status_t LookupPathImpl(const formats_disc_lookup_request_t* request,
                            formats_disc_lookup_result_t* result) noexcept
{
    if (request == nullptr || result == nullptr || !RequestValid(&request->header, sizeof(*request)))
    {
        return ABI_STATUS_INVALID_ARGUMENT;
    }
    if (request->image == nullptr || request->path == nullptr || request->path_size == 0U)
    {
        return ABI_STATUS_INVALID_ARGUMENT;
    }
    bool is_raw = false;
    if (!DetectImageLayout(request->image, request->image_size, is_raw))
    {
        return ABI_STATUS_CORRUPT_DATA;
    }
    const std::uint8_t* pvd =
        SectorUserData(request->image, request->image_size, FORMATS_DISC_PVD_SECTOR, is_raw);
    formats_disc_iso_entry_t current{};
    std::uint32_t root_len = 0U;
    bool empty = false;
    if (DecodeDirRecord(pvd + FORMATS_DISC_PVD_ROOT_RECORD_OFFSET,
                        FORMATS_DISC_ISO_SECTOR_BYTES - FORMATS_DISC_PVD_ROOT_RECORD_OFFSET,
                        root_len, empty, current) != ABI_STATUS_OK ||
        empty)
    {
        return ABI_STATUS_CORRUPT_DATA;
    }
    std::string_view remaining(request->path, request->path_size);
    while (!remaining.empty() && remaining.front() == '/')
    {
        remaining.remove_prefix(1U);
    }
    while (!remaining.empty())
    {
        const std::size_t slash = remaining.find('/');
        const std::string_view part =
            slash == std::string_view::npos ? remaining : remaining.substr(0U, slash);
        remaining = slash == std::string_view::npos ? std::string_view{} : remaining.substr(slash + 1U);
        while (!remaining.empty() && remaining.front() == '/')
        {
            remaining.remove_prefix(1U);
        }
        if (part.empty() || part == "." || part == "..")
        {
            return ABI_STATUS_INVALID_ARGUMENT;
        }
        if (current.is_directory == 0U)
        {
            return ABI_STATUS_NOT_FOUND;
        }
        const std::uint32_t dir_sectors =
            (current.size + FORMATS_DISC_ISO_SECTOR_BYTES - 1U) / FORMATS_DISC_ISO_SECTOR_BYTES;
        bool found = false;
        for (std::uint32_t s = 0; s < dir_sectors && !found; ++s)
        {
            const std::uint8_t* sec =
                SectorUserData(request->image, request->image_size, current.lba + s, is_raw);
            if (sec == nullptr)
            {
                return ABI_STATUS_CORRUPT_DATA;
            }
            std::size_t cursor = 0U;
            while (cursor < FORMATS_DISC_ISO_SECTOR_BYTES)
            {
                formats_disc_iso_entry_t entry{};
                std::uint32_t rec_len = 0U;
                bool rec_empty = false;
                const abi_status_t st = DecodeDirRecord(sec + cursor,
                                                        FORMATS_DISC_ISO_SECTOR_BYTES - cursor,
                                                        rec_len, rec_empty, entry);
                if (st != ABI_STATUS_OK)
                {
                    return st;
                }
                if (rec_empty)
                {
                    break;
                }
                if (AsciiEqIgnoreCase(std::string_view(entry.name, entry.name_length), part))
                {
                    current = entry;
                    found = true;
                    break;
                }
                cursor += rec_len;
            }
        }
        if (!found)
        {
            return ABI_STATUS_NOT_FOUND;
        }
    }
    InitResultHeader(result);
    result->entry = current;
    return ABI_STATUS_OK;
}
} // namespace formats::disc::detail
