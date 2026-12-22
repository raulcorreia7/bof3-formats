#include "script_internal.hpp"

namespace formats::script::detail
{
namespace
{
bool ValidateSection(const std::uint8_t* data, std::size_t base, std::size_t end,
                     std::uint32_t* out_slots, std::uint32_t* out_records) noexcept
{
    if (end <= base || (end - base) < FORMATS_SCRIPT_TABLE_WORD_BYTES)
    {
        return false;
    }
    const std::size_t limit = end - base;
    const std::size_t table_bytes = static_cast<std::size_t>(ReadLe16(data + base));
    if (table_bytes == 0U || (table_bytes % FORMATS_SCRIPT_TABLE_WORD_BYTES) != 0U ||
        table_bytes > limit)
    {
        return false;
    }
    const std::size_t slot_count = table_bytes / FORMATS_SCRIPT_TABLE_WORD_BYTES;
    std::uint32_t record_count = 0U;
    std::size_t last_distinct = 0U;
    bool have_distinct = false;
    for (std::size_t i = 0U; i < slot_count; ++i)
    {
        const std::size_t off =
            static_cast<std::size_t>(ReadLe16(data + base + (i * FORMATS_SCRIPT_TABLE_WORD_BYTES)));
        if (off > limit)
        {
            return false;
        }
        bool seen = false;
        for (std::size_t j = 0U; j < i; ++j)
        {
            const std::size_t prev = static_cast<std::size_t>(
                ReadLe16(data + base + (j * FORMATS_SCRIPT_TABLE_WORD_BYTES)));
            if (prev == off)
            {
                seen = true;
                break;
            }
        }
        if (!seen)
        {
            if (have_distinct && off <= last_distinct)
            {
                return false;
            }
            last_distinct = off;
            have_distinct = true;
            record_count += 1U;
        }
    }
    *out_slots = static_cast<std::uint32_t>(slot_count);
    *out_records = record_count;
    return true;
}

bool SectionBounds(const std::uint8_t* data, std::size_t size, std::uint32_t section_index,
                   std::size_t* out_base, std::size_t* out_end) noexcept
{
    const std::size_t dir_bytes = static_cast<std::size_t>(ReadLe32(data));
    const std::size_t section_count = dir_bytes / FORMATS_SCRIPT_DIR_WORD_BYTES;
    if (section_index >= section_count)
    {
        return false;
    }
    const std::size_t base =
        section_index == 0U
            ? dir_bytes
            : static_cast<std::size_t>(ReadLe32(data + (section_index * FORMATS_SCRIPT_DIR_WORD_BYTES)));
    const std::size_t end =
        (section_index + 1U == section_count)
            ? size
            : static_cast<std::size_t>(
                  ReadLe32(data + ((section_index + 1U) * FORMATS_SCRIPT_DIR_WORD_BYTES)));
    if (base >= end || end > size)
    {
        return false;
    }
    *out_base = base;
    *out_end = end;
    return true;
}
} // namespace

abi_status_t ParseScriptTable(const std::uint8_t* data, std::size_t size,
                              formats_script_table_info_t* out) noexcept
{
    if (data == nullptr || out == nullptr)
    {
        return ABI_STATUS_INVALID_ARGUMENT;
    }
    *out = formats_script_table_info_t{};
    out->header.abi_version = FORMATS_SCRIPT_API_VERSION;
    out->header.struct_size = static_cast<std::uint32_t>(sizeof(*out));

    if (size < kMinTableBytes)
    {
        return ABI_STATUS_OK;
    }
    const std::size_t dir_bytes = static_cast<std::size_t>(ReadLe32(data));
    if (dir_bytes < FORMATS_SCRIPT_DIR_WORD_BYTES ||
        (dir_bytes % FORMATS_SCRIPT_DIR_WORD_BYTES) != 0U || dir_bytes > size)
    {
        return ABI_STATUS_OK;
    }
    const std::size_t section_count = dir_bytes / FORMATS_SCRIPT_DIR_WORD_BYTES;
    std::size_t prev_base = dir_bytes;
    for (std::size_t i = 1U; i < section_count; ++i)
    {
        const std::size_t base =
            static_cast<std::size_t>(ReadLe32(data + (i * FORMATS_SCRIPT_DIR_WORD_BYTES)));
        if (base <= prev_base || base >= size)
        {
            return ABI_STATUS_OK;
        }
        prev_base = base;
    }

    std::uint32_t total_slots = 0U;
    std::uint32_t total_records = 0U;
    for (std::size_t i = 0U; i < section_count; ++i)
    {
        std::size_t base = 0U;
        std::size_t end = 0U;
        if (!SectionBounds(data, size, static_cast<std::uint32_t>(i), &base, &end))
        {
            return ABI_STATUS_OK;
        }
        std::uint32_t sec_slots = 0U;
        std::uint32_t sec_records = 0U;
        if (!ValidateSection(data, base, end, &sec_slots, &sec_records))
        {
            return ABI_STATUS_OK;
        }
        total_slots += sec_slots;
        total_records += sec_records;
    }

    out->valid = 1U;
    out->dir_bytes = static_cast<std::uint32_t>(dir_bytes);
    out->section_count = static_cast<std::uint32_t>(section_count);
    out->total_slot_count = total_slots;
    out->total_record_count = total_records;
    return ABI_STATUS_OK;
}

abi_status_t LookupTableRecord(const std::uint8_t* data, std::size_t size,
                               std::uint32_t section_index, std::uint32_t slot_index,
                               std::size_t* out_offset, std::size_t* out_length) noexcept
{
    if (out_offset == nullptr || out_length == nullptr)
    {
        return ABI_STATUS_INVALID_ARGUMENT;
    }
    formats_script_table_info_t info{};
    const abi_status_t status = ParseScriptTable(data, size, &info);
    if (status != ABI_STATUS_OK)
    {
        return status;
    }
    if (info.valid == 0U)
    {
        return ABI_STATUS_CORRUPT_DATA;
    }
    if (section_index >= info.section_count)
    {
        return ABI_STATUS_NOT_FOUND;
    }
    std::size_t base = 0U;
    std::size_t end = 0U;
    if (!SectionBounds(data, size, section_index, &base, &end))
    {
        return ABI_STATUS_CORRUPT_DATA;
    }
    const std::size_t table_bytes = static_cast<std::size_t>(ReadLe16(data + base));
    const std::size_t slot_count = table_bytes / FORMATS_SCRIPT_TABLE_WORD_BYTES;
    if (slot_index >= slot_count)
    {
        return ABI_STATUS_NOT_FOUND;
    }
    const std::size_t limit = end - base;
    const std::size_t start = static_cast<std::size_t>(
        ReadLe16(data + base + (static_cast<std::size_t>(slot_index) * FORMATS_SCRIPT_TABLE_WORD_BYTES)));
    std::size_t stop = limit;
    for (std::size_t i = 0U; i < slot_count; ++i)
    {
        const std::size_t cand =
            static_cast<std::size_t>(ReadLe16(data + base + (i * FORMATS_SCRIPT_TABLE_WORD_BYTES)));
        if (cand > start && cand < stop)
        {
            stop = cand;
        }
    }
    *out_offset = base + start;
    *out_length = stop - start;
    return ABI_STATUS_OK;
}
} // namespace formats::script::detail
