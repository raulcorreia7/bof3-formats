#pragma once

#include "formats/emi/abi.h"

#include <cstddef>
#include <cstdint>

namespace formats::emi::detail
{
struct ParsedHeader
{
    std::uint32_t kind = FORMATS_EMI_KIND_EMI;
    std::uint32_t version = 0U;
    std::uint32_t entry_count = 0U;
};

std::uint16_t ReadLe16(const std::uint8_t* data) noexcept;
std::uint32_t ReadLe32(const std::uint8_t* data) noexcept;
void WriteLe16(std::uint8_t* data, std::uint16_t value) noexcept;
void WriteLe32(std::uint8_t* data, std::uint32_t value) noexcept;
bool AlignSector(std::uint64_t value, std::uint64_t* aligned) noexcept;

abi_status_t ParseHeader(const formats_emi_archive_view_t& view, ParsedHeader* out) noexcept;
abi_status_t WalkEntry(const formats_emi_archive_view_t& view, std::uint32_t count,
                       std::uint32_t target_index, formats_emi_entry_result_t* out,
                       std::uint32_t* failing_entry) noexcept;
abi_status_t PackArchive(const formats_emi_pack_request_t* request,
                         formats_emi_pack_result_t* result) noexcept;
} // namespace formats::emi::detail
