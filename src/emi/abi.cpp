#include "formats/emi/abi.h"
#include "codec.hpp"

#include <cstddef>
#include <cstdint>
#include <cstring>

namespace
{
constexpr std::size_t kTocFileTypeOffsetBytes = 12U;

bool RequestValid(const abi_header_t* header, std::size_t minimum_size) noexcept
{
    return abi_header_compatible(header, FORMATS_EMI_API_VERSION,
                                 static_cast<std::uint32_t>(minimum_size)) != 0;
}

void InitResultHeader(abi_header_t* header, std::size_t size) noexcept
{
    header->abi_version = FORMATS_EMI_API_VERSION;
    header->struct_size = static_cast<std::uint32_t>(size);
}

abi_status_t InspectImpl(const formats_emi_inspect_request_t* request,
                         formats_emi_inspect_result_t* result) noexcept
{
    if (request == nullptr || result == nullptr ||
        !RequestValid(&request->header, sizeof(*request)))
    {
        return ABI_STATUS_INVALID_ARGUMENT;
    }
    formats::emi::detail::ParsedHeader hdr{};
    abi_status_t status = formats::emi::detail::ParseHeader(request->archive, &hdr);
    if (status != ABI_STATUS_OK)
    {
        return status;
    }
    status = formats::emi::detail::WalkEntry(request->archive, hdr.entry_count, hdr.entry_count,
                                             nullptr, nullptr);
    if (status != ABI_STATUS_OK)
    {
        return status;
    }
    *result = formats_emi_inspect_result_t{};
    InitResultHeader(&result->header, sizeof(*result));
    result->kind = hdr.kind;
    result->version = hdr.version;
    result->entry_count = hdr.entry_count;
    result->sector_bytes = FORMATS_EMI_SECTOR_BYTES;
    return ABI_STATUS_OK;
}

abi_status_t ValidateImpl(const formats_emi_inspect_request_t* request,
                          formats_emi_validate_result_t* result) noexcept
{
    if (request == nullptr || result == nullptr ||
        !RequestValid(&request->header, sizeof(*request)))
    {
        return ABI_STATUS_INVALID_ARGUMENT;
    }
    *result = formats_emi_validate_result_t{};
    InitResultHeader(&result->header, sizeof(*result));
    formats::emi::detail::ParsedHeader hdr{};
    if (formats::emi::detail::ParseHeader(request->archive, &hdr) != ABI_STATUS_OK)
    {
        return ABI_STATUS_OK;
    }
    std::uint32_t failing = 0U;
    if (formats::emi::detail::WalkEntry(request->archive, hdr.entry_count, hdr.entry_count, nullptr,
                                        &failing) != ABI_STATUS_OK)
    {
        result->failing_entry = failing;
        return ABI_STATUS_OK;
    }
    result->valid = 1U;
    return ABI_STATUS_OK;
}

abi_status_t ReadEntryImpl(const formats_emi_entry_request_t* request,
                           formats_emi_entry_result_t* result) noexcept
{
    if (request == nullptr || result == nullptr ||
        !RequestValid(&request->header, sizeof(*request)))
    {
        return ABI_STATUS_INVALID_ARGUMENT;
    }
    formats::emi::detail::ParsedHeader hdr{};
    abi_status_t status = formats::emi::detail::ParseHeader(request->archive, &hdr);
    if (status != ABI_STATUS_OK)
    {
        return status;
    }
    if (request->index >= hdr.entry_count)
    {
        return ABI_STATUS_NOT_FOUND;
    }
    formats_emi_entry_result_t entry{};
    status = formats::emi::detail::WalkEntry(request->archive, hdr.entry_count, request->index,
                                             &entry, nullptr);
    if (status != ABI_STATUS_OK)
    {
        return status;
    }
    *result = entry;
    InitResultHeader(&result->header, sizeof(*result));
    return ABI_STATUS_OK;
}

abi_status_t FindByTypeImpl(const formats_emi_find_request_t* request,
                            formats_emi_entry_result_t* result) noexcept
{
    if (request == nullptr || result == nullptr ||
        !RequestValid(&request->header, sizeof(*request)))
    {
        return ABI_STATUS_INVALID_ARGUMENT;
    }
    formats::emi::detail::ParsedHeader hdr{};
    abi_status_t status = formats::emi::detail::ParseHeader(request->archive, &hdr);
    if (status != ABI_STATUS_OK)
    {
        return status;
    }
    std::uint32_t seen = 0U;
    for (std::uint32_t i = 0; i < hdr.entry_count; ++i)
    {
        const std::uint8_t* rec = request->archive.data + FORMATS_EMI_HEADER_BYTES +
                                  (static_cast<std::size_t>(i) * FORMATS_EMI_TOC_ENTRY_BYTES);
        if (formats::emi::detail::ReadLe16(rec + kTocFileTypeOffsetBytes) == request->file_type)
        {
            if (seen == request->occurrence)
            {
                formats_emi_entry_result_t entry{};
                status = formats::emi::detail::WalkEntry(request->archive, hdr.entry_count, i,
                                                         &entry, nullptr);
                if (status != ABI_STATUS_OK)
                {
                    return status;
                }
                *result = entry;
                InitResultHeader(&result->header, sizeof(*result));
                return ABI_STATUS_OK;
            }
            ++seen;
        }
    }
    return ABI_STATUS_NOT_FOUND;
}

abi_status_t ExtractEntryImpl(const formats_emi_extract_request_t* request,
                              formats_emi_extract_result_t* result) noexcept
{
    if (request == nullptr || result == nullptr ||
        !RequestValid(&request->header, sizeof(*request)))
    {
        return ABI_STATUS_INVALID_ARGUMENT;
    }
    formats::emi::detail::ParsedHeader hdr{};
    abi_status_t status = formats::emi::detail::ParseHeader(request->archive, &hdr);
    if (status != ABI_STATUS_OK)
    {
        return status;
    }
    if (request->index >= hdr.entry_count)
    {
        return ABI_STATUS_NOT_FOUND;
    }
    formats_emi_entry_result_t entry{};
    status = formats::emi::detail::WalkEntry(request->archive, hdr.entry_count, request->index,
                                             &entry, nullptr);
    if (status != ABI_STATUS_OK)
    {
        return status;
    }
    *result = formats_emi_extract_result_t{};
    InitResultHeader(&result->header, sizeof(*result));
    result->bytes_needed = entry.size;
    if (request->out_capacity < entry.size)
    {
        return ABI_STATUS_BUFFER_TOO_SMALL;
    }
    if (entry.size > 0U)
    {
        if (request->out_data == nullptr)
        {
            return ABI_STATUS_INVALID_ARGUMENT;
        }
        std::memcpy(request->out_data, request->archive.data + entry.offset, entry.size);
    }
    result->bytes_written = entry.size;
    return ABI_STATUS_OK;
}

abi_status_t PackImpl(const formats_emi_pack_request_t* request,
                      formats_emi_pack_result_t* result) noexcept
{
    if (request == nullptr || result == nullptr ||
        !RequestValid(&request->header, sizeof(*request)))
    {
        return ABI_STATUS_INVALID_ARGUMENT;
    }
    *result = formats_emi_pack_result_t{};
    InitResultHeader(&result->header, sizeof(*result));
    return formats::emi::detail::PackArchive(request, result);
}

constexpr formats_emi_api_t kApi = {
    .header = {.abi_version = FORMATS_EMI_API_VERSION,
               .struct_size = static_cast<std::uint32_t>(sizeof(formats_emi_api_t))},
    .inspect = &InspectImpl,
    .validate = &ValidateImpl,
    .read_entry = &ReadEntryImpl,
    .find_by_type = &FindByTypeImpl,
    .extract_entry = &ExtractEntryImpl,
    .pack = &PackImpl,
};
} // namespace

extern "C" FORMATS_EMI_PUBLIC const formats_emi_api_t* formats_emi_api(void)
{
    return &kApi;
}
