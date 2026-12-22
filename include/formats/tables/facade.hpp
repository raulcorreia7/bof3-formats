#pragma once

#include <formats/tables/abi.h>
#include <sdk/abi.hpp>

#include <cstdint>
#include <span>
#include <string_view>

namespace formats::tables
{
inline constexpr std::uint32_t kModuleId = FORMATS_TABLES_MODULE_ID;
inline constexpr std::size_t kPayloadStartBytes = FORMATS_TABLES_PAYLOAD_START_BYTES;
inline constexpr std::size_t kNameBytes = FORMATS_TABLES_NAME_BYTES;
inline constexpr std::size_t kShopSlots = FORMATS_TABLES_SHOP_SLOTS;
inline constexpr std::size_t kEncounterSlots = FORMATS_TABLES_ENCOUNTER_SLOTS;
inline constexpr std::size_t kMasterSkills = FORMATS_TABLES_MASTER_SKILLS;
inline constexpr std::uint32_t kMaxGrowthNibble = FORMATS_TABLES_MAX_GROWTH_NIBBLE;
inline constexpr std::uint32_t kMaxLevel = FORMATS_TABLES_MAX_LEVEL;
inline constexpr std::uint32_t kMaxPercent = FORMATS_TABLES_MAX_PERCENT;

inline bool api_compatible(const formats_tables_api_t* api) noexcept
{
    return api != nullptr &&
           sdk::header_compatible(api->header, FORMATS_TABLES_API_VERSION,
                                  sizeof(formats_tables_api_t)) &&
           api->get_table_info != nullptr && api->validate_payload_table != nullptr &&
           api->decode_record != nullptr && api->encode_record != nullptr;
}

struct TableInfo
{
    formats_tables_kind_t kind = FORMATS_TABLES_KIND_ITEMS;
    std::uint32_t archive_offset = 0U;
    std::uint32_t payload_offset = 0U;
    std::uint32_t record_count = 0U;
    std::uint32_t record_bytes = 0U;
    bool native_game_emi = false;
    std::uint32_t magic = 0U;
    std::uint32_t codec_version = 0U;
};

struct ValidationInfo
{
    bool valid = false;
    std::uint32_t start_offset = 0U;
    std::uint32_t required_bytes = 0U;
    std::uint32_t record_count = 0U;
};

class Codec
{
  public:
    explicit Codec(const formats_tables_api_t* api,
                   const abi_diagnostic_sink_t* diagnostics = nullptr) noexcept
        : m_api(api), m_diagnostics(diagnostics)
    {
    }

    [[nodiscard]] bool valid() const noexcept { return api_compatible(m_api); }

    [[nodiscard]] sdk::Result<TableInfo> get_table_info(formats_tables_kind_t kind) const
    {
        if (!valid())
        {
            return fail(ABI_STATUS_INVALID_STATE, "tables API table is incompatible", __FILE__,
                        __LINE__);
        }
        formats_tables_info_request_t request{};
        request.header =
            sdk::header_for<formats_tables_info_request_t>(FORMATS_TABLES_API_VERSION);
        request.kind = static_cast<std::uint32_t>(kind);
        formats_tables_info_result_t result{};
        const abi_status_t status = m_api->get_table_info(&request, &result);
        if (status != ABI_STATUS_OK)
        {
            return fail(status, "tables get_table_info failed", __FILE__, __LINE__);
        }
        if (!sdk::header_compatible(result.header, FORMATS_TABLES_API_VERSION, sizeof(result)))
        {
            return fail(ABI_STATUS_INVALID_STATE, "tables info result header incompatible",
                        __FILE__, __LINE__);
        }
        return TableInfo{
            .kind = static_cast<formats_tables_kind_t>(result.kind),
            .archive_offset = result.archive_offset,
            .payload_offset = result.payload_offset,
            .record_count = result.record_count,
            .record_bytes = result.record_bytes,
            .native_game_emi = result.native_game_emi != 0U,
            .magic = result.magic,
            .codec_version = result.codec_version,
        };
    }

    [[nodiscard]] sdk::Result<ValidationInfo>
    validate_payload_table(std::span<const std::uint8_t> payload, formats_tables_kind_t kind) const
    {
        if (!valid())
        {
            return fail(ABI_STATUS_INVALID_STATE, "tables API table is incompatible", __FILE__,
                        __LINE__);
        }
        formats_tables_validate_request_t request{};
        request.header =
            sdk::header_for<formats_tables_validate_request_t>(FORMATS_TABLES_API_VERSION);
        request.payload = payload.data();
        request.payload_size = payload.size();
        request.kind = static_cast<std::uint32_t>(kind);
        formats_tables_validate_result_t result{};
        const abi_status_t status = m_api->validate_payload_table(&request, &result);
        if (status != ABI_STATUS_OK)
        {
            return fail(status, "tables validate_payload_table failed", __FILE__, __LINE__);
        }
        if (!sdk::header_compatible(result.header, FORMATS_TABLES_API_VERSION, sizeof(result)))
        {
            return fail(ABI_STATUS_INVALID_STATE, "tables validate result header incompatible",
                        __FILE__, __LINE__);
        }
        return ValidationInfo{
            .valid = result.valid != 0U,
            .start_offset = result.start_offset,
            .required_bytes = result.required_bytes,
            .record_count = result.record_count,
        };
    }

    [[nodiscard]] sdk::Result<formats_tables_record_t>
    decode_record(formats_tables_kind_t kind, std::span<const std::uint8_t> bytes) const
    {
        if (!valid())
        {
            return fail(ABI_STATUS_INVALID_STATE, "tables API table is incompatible", __FILE__,
                        __LINE__);
        }
        formats_tables_decode_request_t request{};
        request.header =
            sdk::header_for<formats_tables_decode_request_t>(FORMATS_TABLES_API_VERSION);
        request.bytes = bytes.data();
        request.byte_size = bytes.size();
        request.kind = static_cast<std::uint32_t>(kind);
        formats_tables_record_t result{};
        const abi_status_t status = m_api->decode_record(&request, &result);
        if (status != ABI_STATUS_OK)
        {
            return fail(status, "tables decode_record failed", __FILE__, __LINE__);
        }
        if (!sdk::header_compatible(result.header, FORMATS_TABLES_API_VERSION, sizeof(result)))
        {
            return fail(ABI_STATUS_INVALID_STATE, "tables record result header incompatible",
                        __FILE__, __LINE__);
        }
        return result;
    }

    [[nodiscard]] sdk::Result<std::size_t> encode_record(const formats_tables_record_t& record,
                                                         std::span<std::uint8_t> out_bytes) const
    {
        if (!valid())
        {
            return fail(ABI_STATUS_INVALID_STATE, "tables API table is incompatible", __FILE__,
                        __LINE__);
        }
        formats_tables_encode_request_t request{};
        request.header =
            sdk::header_for<formats_tables_encode_request_t>(FORMATS_TABLES_API_VERSION);
        request.record = &record;
        request.out_bytes = out_bytes.data();
        request.out_capacity = out_bytes.size();
        formats_tables_encode_result_t result{};
        const abi_status_t status = m_api->encode_record(&request, &result);
        if (status != ABI_STATUS_OK)
        {
            return fail(status, "tables encode_record failed", __FILE__, __LINE__);
        }
        if (!sdk::header_compatible(result.header, FORMATS_TABLES_API_VERSION, sizeof(result)))
        {
            return fail(ABI_STATUS_INVALID_STATE, "tables encode result header incompatible",
                        __FILE__, __LINE__);
        }
        return result.bytes_written;
    }

    [[nodiscard]] static formats_tables_record_t make_record(formats_tables_kind_t kind) noexcept
    {
        formats_tables_record_t record{};
        record.header = sdk::header_for<formats_tables_record_t>(FORMATS_TABLES_API_VERSION);
        record.kind = static_cast<std::uint32_t>(kind);
        return record;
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

    const formats_tables_api_t* m_api;
    const abi_diagnostic_sink_t* m_diagnostics;
};
} // namespace formats::tables
