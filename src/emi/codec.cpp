#include "codec.hpp"

#include <array>
#include <cstring>
#include <limits>

namespace formats::emi::detail
{
namespace
{
constexpr std::array<std::uint8_t, FORMATS_EMI_MAGIC_BYTES> kEmiMagic = {'M', 'A', 'T', 'H',
                                                                         '_', 'T', 'B', 'L'};
constexpr std::array<std::uint8_t, FORMATS_EMI_MAGIC_BYTES> kVemiMagic = {'V', 'E', 'M', 'I',
                                                                          0U,  0U,  0U,  0U};
constexpr std::size_t kMagicOffsetBytes = 8U;
constexpr std::size_t kVersionOffsetBytes = 4U;
constexpr std::size_t kTocRamPtrOffsetBytes = 4U;
constexpr std::size_t kTocFirst4OffsetBytes = 8U;
constexpr std::size_t kTocFileTypeOffsetBytes = 12U;
constexpr std::uint32_t kByteMask = 0xFFU;
constexpr std::uint32_t kShiftByte1 = 8U;
constexpr std::uint32_t kShiftByte2 = 16U;
constexpr std::uint32_t kShiftByte3 = 24U;
} // namespace

std::uint16_t ReadLe16(const std::uint8_t* data) noexcept
{
    return static_cast<std::uint16_t>(static_cast<std::uint16_t>(data[0]) |
                                      static_cast<std::uint16_t>(data[1]) << kShiftByte1);
}

std::uint32_t ReadLe32(const std::uint8_t* data) noexcept
{
    return static_cast<std::uint32_t>(data[0]) |
           (static_cast<std::uint32_t>(data[1]) << kShiftByte1) |
           (static_cast<std::uint32_t>(data[2]) << kShiftByte2) |
           (static_cast<std::uint32_t>(data[3]) << kShiftByte3);
}

void WriteLe16(std::uint8_t* data, std::uint16_t value) noexcept
{
    data[0] = static_cast<std::uint8_t>(value & kByteMask);
    data[1] = static_cast<std::uint8_t>((value >> kShiftByte1) & kByteMask);
}

void WriteLe32(std::uint8_t* data, std::uint32_t value) noexcept
{
    data[0] = static_cast<std::uint8_t>(value & kByteMask);
    data[1] = static_cast<std::uint8_t>((value >> kShiftByte1) & kByteMask);
    data[2] = static_cast<std::uint8_t>((value >> kShiftByte2) & kByteMask);
    data[3] = static_cast<std::uint8_t>((value >> kShiftByte3) & kByteMask);
}

bool AlignSector(std::uint64_t value, std::uint64_t* aligned) noexcept
{
    constexpr std::uint64_t kSectorBytes = FORMATS_EMI_SECTOR_BYTES;
    constexpr std::uint64_t kSectorMask = kSectorBytes - 1U;
    if (value > std::numeric_limits<std::uint64_t>::max() - kSectorMask)
    {
        return false;
    }
    *aligned = (value + kSectorMask) & ~kSectorMask;
    return true;
}

abi_status_t ParseHeader(const formats_emi_archive_view_t& view, ParsedHeader* out) noexcept
{
    if (view.data == nullptr || view.size < FORMATS_EMI_HEADER_BYTES)
    {
        return ABI_STATUS_CORRUPT_DATA;
    }
    const std::uint8_t* magic = view.data + kMagicOffsetBytes;
    if (std::memcmp(magic, kEmiMagic.data(), kEmiMagic.size()) == 0)
    {
        out->kind = FORMATS_EMI_KIND_EMI;
    }
    else if (std::memcmp(magic, kVemiMagic.data(), kVemiMagic.size()) == 0)
    {
        out->kind = FORMATS_EMI_KIND_VEMI;
    }
    else
    {
        return ABI_STATUS_CORRUPT_DATA;
    }
    const std::uint32_t count = ReadLe32(view.data);
    out->version = ReadLe32(view.data + kVersionOffsetBytes);
    if (count > FORMATS_EMI_MAX_TOC_ENTRIES)
    {
        return ABI_STATUS_CORRUPT_DATA;
    }
    const std::size_t toc_end =
        FORMATS_EMI_HEADER_BYTES + (static_cast<std::size_t>(count) * FORMATS_EMI_TOC_ENTRY_BYTES);
    if (toc_end > FORMATS_EMI_SECTOR_BYTES || toc_end > view.size)
    {
        return ABI_STATUS_CORRUPT_DATA;
    }
    out->entry_count = count;
    return ABI_STATUS_OK;
}

abi_status_t WalkEntry(const formats_emi_archive_view_t& view, std::uint32_t count,
                       std::uint32_t target_index, formats_emi_entry_result_t* out,
                       std::uint32_t* failing_entry) noexcept
{
    std::uint64_t offset = FORMATS_EMI_SECTOR_BYTES;
    for (std::uint32_t i = 0; i < count; ++i)
    {
        const std::uint8_t* rec = view.data + FORMATS_EMI_HEADER_BYTES +
                                  (static_cast<std::size_t>(i) * FORMATS_EMI_TOC_ENTRY_BYTES);
        const std::uint32_t entry_size = ReadLe32(rec);
        if (offset > view.size || entry_size > (view.size - offset))
        {
            if (failing_entry != nullptr)
            {
                *failing_entry = i;
            }
            return ABI_STATUS_CORRUPT_DATA;
        }
        if (out != nullptr && i == target_index)
        {
            out->index = i;
            out->size = entry_size;
            out->offset = offset;
            out->ram_ptr = ReadLe32(rec + kTocRamPtrOffsetBytes);
            out->first4 = ReadLe32(rec + kTocFirst4OffsetBytes);
            out->file_type = ReadLe16(rec + kTocFileTypeOffsetBytes);
        }
        std::uint64_t next_offset = 0U;
        if (!AlignSector(offset + entry_size, &next_offset))
        {
            if (failing_entry != nullptr)
            {
                *failing_entry = i;
            }
            return ABI_STATUS_CORRUPT_DATA;
        }
        offset = next_offset;
    }
    return ABI_STATUS_OK;
}

abi_status_t PackArchive(const formats_emi_pack_request_t* request,
                         formats_emi_pack_result_t* result) noexcept
{
    if ((request->kind != FORMATS_EMI_KIND_EMI && request->kind != FORMATS_EMI_KIND_VEMI) ||
        request->entry_count > FORMATS_EMI_MAX_TOC_ENTRIES ||
        (request->entry_count > 0U && request->entries == nullptr))
    {
        return ABI_STATUS_INVALID_ARGUMENT;
    }
    std::uint64_t total = FORMATS_EMI_SECTOR_BYTES;
    for (std::size_t i = 0; i < request->entry_count; ++i)
    {
        const auto& entry = request->entries[i];
        if ((entry.size > 0U && entry.data == nullptr) ||
            entry.size > std::numeric_limits<std::uint32_t>::max())
        {
            return ABI_STATUS_INVALID_ARGUMENT;
        }
        std::uint64_t next = 0U;
        if (!AlignSector(total + entry.size, &next))
        {
            return ABI_STATUS_INVALID_ARGUMENT;
        }
        total = next;
    }
    if (total > std::numeric_limits<std::size_t>::max())
    {
        return ABI_STATUS_OUT_OF_MEMORY;
    }
    result->bytes_needed = static_cast<std::size_t>(total);
    if (request->out_capacity < result->bytes_needed)
    {
        return ABI_STATUS_BUFFER_TOO_SMALL;
    }
    if (request->out_data == nullptr)
    {
        return ABI_STATUS_INVALID_ARGUMENT;
    }
    std::memset(request->out_data, 0, result->bytes_needed);
    WriteLe32(request->out_data, static_cast<std::uint32_t>(request->entry_count));
    WriteLe32(request->out_data + kVersionOffsetBytes, request->version);
    const auto& magic = (request->kind == FORMATS_EMI_KIND_VEMI) ? kVemiMagic : kEmiMagic;
    std::memcpy(request->out_data + kMagicOffsetBytes, magic.data(), magic.size());
    std::uint64_t cursor = FORMATS_EMI_SECTOR_BYTES;
    for (std::size_t i = 0; i < request->entry_count; ++i)
    {
        const auto& entry = request->entries[i];
        std::uint8_t* rec =
            request->out_data + FORMATS_EMI_HEADER_BYTES + (i * FORMATS_EMI_TOC_ENTRY_BYTES);
        WriteLe32(rec, static_cast<std::uint32_t>(entry.size));
        WriteLe32(rec + kTocRamPtrOffsetBytes, entry.ram_ptr);
        WriteLe32(rec + kTocFirst4OffsetBytes, entry.first4);
        WriteLe16(rec + kTocFileTypeOffsetBytes, entry.file_type);
        if (entry.size > 0U)
        {
            std::memcpy(request->out_data + cursor, entry.data, entry.size);
        }
        std::uint64_t next = 0U;
        (void)AlignSector(cursor + entry.size, &next);
        cursor = next;
    }
    result->bytes_written = result->bytes_needed;
    return ABI_STATUS_OK;
}
} // namespace formats::emi::detail
