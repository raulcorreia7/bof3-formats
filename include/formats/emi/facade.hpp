#pragma once

#include "formats/emi/abi.h"
#include "sdk/abi.hpp"

#include <cstdint>
#include <span>
#include <string_view>

namespace formats::emi
{
inline constexpr std::size_t kHeaderBytes = FORMATS_EMI_HEADER_BYTES;
inline constexpr std::size_t kTocEntryBytes = FORMATS_EMI_TOC_ENTRY_BYTES;
inline constexpr std::size_t kSectorBytes = FORMATS_EMI_SECTOR_BYTES;
inline constexpr std::size_t kMaxTocEntries = FORMATS_EMI_MAX_TOC_ENTRIES;
inline constexpr std::uint32_t kKindEmi = FORMATS_EMI_KIND_EMI;
inline constexpr std::uint32_t kKindVemi = FORMATS_EMI_KIND_VEMI;
inline constexpr std::uint32_t kModuleId = 0x1002U;

inline bool api_compatible(const formats_emi_api_t* api) noexcept
{
    return api != nullptr &&
           sdk::header_compatible(api->header, FORMATS_EMI_API_VERSION,
                                  sizeof(formats_emi_api_t)) &&
           api->inspect != nullptr && api->validate != nullptr &&
           api->read_entry != nullptr && api->find_by_type != nullptr &&
           api->extract_entry != nullptr && api->pack != nullptr;
}

struct ArchiveInfo
{
    std::uint32_t kind = kKindEmi;
    std::uint32_t version = 0U;
    std::uint32_t entry_count = 0U;
    std::uint32_t sector_bytes = 0U;
};

struct EntryInfo
{
    std::uint32_t index = 0U;
    std::uint32_t size = 0U;
    std::uint64_t offset = 0U;
    std::uint32_t ram_ptr = 0U;
    std::uint32_t first4 = 0U;
    std::uint16_t file_type = 0U;
};

struct PackEntry
{
    std::span<const std::uint8_t> data{};
    std::uint32_t ram_ptr = 0U;
    std::uint32_t first4 = 0U;
    std::uint16_t file_type = 0U;
};

struct ValidationInfo
{
    bool valid = false;
    std::uint32_t failing_entry = 0U;
};

class Codec
{
  public:
    explicit Codec(const formats_emi_api_t* api,
                   const abi_diagnostic_sink_t* diagnostics = nullptr) noexcept
        : m_api(api), m_diagnostics(diagnostics)
    {
    }

    [[nodiscard]] bool valid() const noexcept { return api_compatible(m_api); }

    [[nodiscard]] sdk::Result<ArchiveInfo> inspect(std::span<const std::uint8_t> archive) const
    {
        if (!valid())
        {
            return fail(ABI_STATUS_INVALID_STATE, "emi API table is incompatible",
                        __FILE__, __LINE__);
        }
        formats_emi_inspect_request_t req{};
        req.header = sdk::header_for<formats_emi_inspect_request_t>(FORMATS_EMI_API_VERSION);
        req.archive = {archive.data(), archive.size()};
        formats_emi_inspect_result_t res{};
        const abi_status_t status = m_api->inspect(&req, &res);
        if (status != ABI_STATUS_OK)
        {
            return fail(status, "emi inspect failed", __FILE__, __LINE__);
        }
        if (!sdk::header_compatible(res.header, FORMATS_EMI_API_VERSION, sizeof(res)))
        {
            return fail(ABI_STATUS_INVALID_STATE, "emi inspect result header incompatible",
                        __FILE__, __LINE__);
        }
        return ArchiveInfo{res.kind, res.version, res.entry_count, res.sector_bytes};
    }

    [[nodiscard]] sdk::Result<ValidationInfo> validate(std::span<const std::uint8_t> archive) const
    {
        if (!valid())
        {
            return fail(ABI_STATUS_INVALID_STATE, "emi API table is incompatible",
                        __FILE__, __LINE__);
        }
        formats_emi_inspect_request_t req{};
        req.header = sdk::header_for<formats_emi_inspect_request_t>(FORMATS_EMI_API_VERSION);
        req.archive = {archive.data(), archive.size()};
        formats_emi_validate_result_t res{};
        const abi_status_t status = m_api->validate(&req, &res);
        if (status != ABI_STATUS_OK)
        {
            return fail(status, "emi validate failed", __FILE__, __LINE__);
        }
        if (!sdk::header_compatible(res.header, FORMATS_EMI_API_VERSION, sizeof(res)))
        {
            return fail(ABI_STATUS_INVALID_STATE, "emi validate result header incompatible",
                        __FILE__, __LINE__);
        }
        return ValidationInfo{res.valid != 0U, res.failing_entry};
    }

    [[nodiscard]] sdk::Result<EntryInfo> read_entry(std::span<const std::uint8_t> archive,
                                                    std::uint32_t index) const
    {
        if (!valid())
        {
            return fail(ABI_STATUS_INVALID_STATE, "emi API table is incompatible",
                        __FILE__, __LINE__);
        }
        formats_emi_entry_request_t req{};
        req.header = sdk::header_for<formats_emi_entry_request_t>(FORMATS_EMI_API_VERSION);
        req.archive = {archive.data(), archive.size()};
        req.index = index;
        formats_emi_entry_result_t res{};
        const abi_status_t status = m_api->read_entry(&req, &res);
        if (status != ABI_STATUS_OK)
        {
            return fail(status, "emi read_entry failed", __FILE__, __LINE__);
        }
        if (!sdk::header_compatible(res.header, FORMATS_EMI_API_VERSION, sizeof(res)))
        {
            return fail(ABI_STATUS_INVALID_STATE, "emi entry result header incompatible",
                        __FILE__, __LINE__);
        }
        return EntryInfo{res.index, res.size, res.offset, res.ram_ptr, res.first4, res.file_type};
    }

    [[nodiscard]] sdk::Result<EntryInfo> find_by_type(std::span<const std::uint8_t> archive,
                                                      std::uint16_t file_type,
                                                      std::uint32_t occurrence = 0U) const
    {
        if (!valid())
        {
            return fail(ABI_STATUS_INVALID_STATE, "emi API table is incompatible",
                        __FILE__, __LINE__);
        }
        formats_emi_find_request_t req{};
        req.header = sdk::header_for<formats_emi_find_request_t>(FORMATS_EMI_API_VERSION);
        req.archive = {archive.data(), archive.size()};
        req.file_type = file_type;
        req.occurrence = occurrence;
        formats_emi_entry_result_t res{};
        const abi_status_t status = m_api->find_by_type(&req, &res);
        if (status != ABI_STATUS_OK)
        {
            return fail(status, "emi find_by_type failed", __FILE__, __LINE__);
        }
        if (!sdk::header_compatible(res.header, FORMATS_EMI_API_VERSION, sizeof(res)))
        {
            return fail(ABI_STATUS_INVALID_STATE, "emi find result header incompatible",
                        __FILE__, __LINE__);
        }
        return EntryInfo{res.index, res.size, res.offset, res.ram_ptr, res.first4, res.file_type};
    }

    [[nodiscard]] sdk::Result<std::size_t> extract_entry(std::span<const std::uint8_t> archive,
                                                         std::uint32_t index,
                                                         std::span<std::uint8_t> out) const
    {
        if (!valid())
        {
            return fail(ABI_STATUS_INVALID_STATE, "emi API table is incompatible",
                        __FILE__, __LINE__);
        }
        formats_emi_extract_request_t req{};
        req.header = sdk::header_for<formats_emi_extract_request_t>(FORMATS_EMI_API_VERSION);
        req.archive = {archive.data(), archive.size()};
        req.index = index;
        req.out_data = out.data();
        req.out_capacity = out.size();
        formats_emi_extract_result_t res{};
        const abi_status_t status = m_api->extract_entry(&req, &res);
        if (status != ABI_STATUS_OK)
        {
            return fail(status, "emi extract_entry failed", __FILE__, __LINE__);
        }
        if (!sdk::header_compatible(res.header, FORMATS_EMI_API_VERSION, sizeof(res)))
        {
            return fail(ABI_STATUS_INVALID_STATE, "emi extract result header incompatible",
                        __FILE__, __LINE__);
        }
        return res.bytes_written;
    }

    [[nodiscard]] sdk::Result<std::size_t> pack(std::uint32_t kind, std::uint32_t version,
                                                std::span<const formats_emi_pack_entry_t> entries,
                                                std::span<std::uint8_t> out) const
    {
        if (!valid())
        {
            return fail(ABI_STATUS_INVALID_STATE, "emi API table is incompatible",
                        __FILE__, __LINE__);
        }
        formats_emi_pack_request_t req{};
        req.header = sdk::header_for<formats_emi_pack_request_t>(FORMATS_EMI_API_VERSION);
        req.kind = kind;
        req.version = version;
        req.entries = entries.data();
        req.entry_count = entries.size();
        req.out_data = out.data();
        req.out_capacity = out.size();
        formats_emi_pack_result_t res{};
        const abi_status_t status = m_api->pack(&req, &res);
        if (status != ABI_STATUS_OK)
        {
            return fail(status, "emi pack failed", __FILE__, __LINE__);
        }
        if (!sdk::header_compatible(res.header, FORMATS_EMI_API_VERSION, sizeof(res)))
        {
            return fail(ABI_STATUS_INVALID_STATE, "emi pack result header incompatible",
                        __FILE__, __LINE__);
        }
        return res.bytes_written;
    }

  private:
    [[nodiscard]] std::unexpected<sdk::Error> fail(abi_status_t status, std::string_view message,
                                                   const char* file,
                                                   std::uint32_t line) const noexcept
    {
        sdk::emit_diagnostic(m_diagnostics, ABI_SEVERITY_ERROR, status, kModuleId, message, 0, file,
                             line);
        return std::unexpected(sdk::Error{status, sdk::status_text(status)});
    }

    const formats_emi_api_t* m_api;
    const abi_diagnostic_sink_t* m_diagnostics;
};
} // namespace formats::emi
