#pragma once

#include <formats/pk4/abi.h>
#include <sdk/abi.hpp>

#include <array>
#include <cstdint>
#include <span>
#include <string>
#include <string_view>

namespace formats::pk4
{
inline constexpr std::uint32_t kModuleId = FORMATS_PK4_MODULE_ID;
inline constexpr std::size_t kSha256Bytes = FORMATS_PK4_SHA256_BYTES;
inline constexpr std::size_t kSaveV2HeaderBytes = FORMATS_PK4_SAVE_V2_HEADER_BYTES;
inline constexpr std::uint32_t kSaveV2Version = FORMATS_PK4_SAVE_V2_VERSION;
inline constexpr std::uint32_t kManifestSchemaV2 = FORMATS_PK4_MANIFEST_SCHEMA_V2;

using Sha256Digest = std::array<std::uint8_t, kSha256Bytes>;

inline bool api_compatible(const formats_pk4_api_t* api) noexcept
{
    return api != nullptr &&
           sdk::header_compatible(api->header, FORMATS_PK4_API_VERSION,
                                  sizeof(formats_pk4_api_t)) &&
           api->sha256 != nullptr && api->build_archive != nullptr &&
           api->index_archive != nullptr && api->extract_entry != nullptr &&
           api->validate_manifest_v2 != nullptr && api->encode_save_v2 != nullptr &&
           api->verify_save_v2 != nullptr && api->decode_save_v2 != nullptr;
}

struct ManifestV2
{
    std::uint32_t schema = 0U;
    std::string id;
    std::string name;
    std::string version;
    std::string category;
    std::string min_engine_version;
};

struct SaveVerifyInfo
{
    bool valid = false;
    std::uint32_t version = 0U;
    std::uint32_t flags = 0U;
    std::uint32_t payload_length = 0U;
    Sha256Digest sha256{};
};

class Codec
{
  public:
    explicit Codec(const formats_pk4_api_t* api,
                   const abi_diagnostic_sink_t* diagnostics = nullptr) noexcept
        : m_api(api), m_diagnostics(diagnostics)
    {
    }

    [[nodiscard]] bool valid() const noexcept { return api_compatible(m_api); }

    [[nodiscard]] sdk::Result<Sha256Digest> sha256(std::span<const std::uint8_t> data) const
    {
        if (!valid())
        {
            return fail(ABI_STATUS_INVALID_STATE, "pk4 API table is incompatible", __FILE__,
                        __LINE__);
        }
        formats_pk4_sha256_request_t request{};
        request.header = sdk::header_for<formats_pk4_sha256_request_t>(FORMATS_PK4_API_VERSION);
        request.data = data.data();
        request.data_size = data.size();
        formats_pk4_sha256_result_t result{};
        const abi_status_t status = m_api->sha256(&request, &result);
        if (status != ABI_STATUS_OK)
        {
            return fail(status, "pk4 sha256 failed", __FILE__, __LINE__);
        }
        Sha256Digest digest{};
        for (std::size_t i = 0U; i < kSha256Bytes; ++i)
        {
            digest[i] = result.digest[i];
        }
        return digest;
    }

    [[nodiscard]] sdk::Result<std::size_t>
    build_archive(std::span<const formats_pk4_input_entry_t> entries,
                  std::span<std::uint8_t> out_archive) const
    {
        if (!valid())
        {
            return fail(ABI_STATUS_INVALID_STATE, "pk4 API table is incompatible", __FILE__,
                        __LINE__);
        }
        formats_pk4_build_request_t request{};
        request.header = sdk::header_for<formats_pk4_build_request_t>(FORMATS_PK4_API_VERSION);
        request.entries = entries.data();
        request.entry_count = entries.size();
        request.out_archive = out_archive.data();
        request.out_capacity = out_archive.size();
        formats_pk4_build_result_t result{};
        const abi_status_t status = m_api->build_archive(&request, &result);
        if (status != ABI_STATUS_OK)
        {
            return fail(status, "pk4 build_archive failed", __FILE__, __LINE__);
        }
        return result.bytes_written;
    }

    [[nodiscard]] sdk::Result<std::size_t>
    index_archive(std::span<const std::uint8_t> archive,
                  std::span<formats_pk4_entry_info_t> out_entries) const
    {
        if (!valid())
        {
            return fail(ABI_STATUS_INVALID_STATE, "pk4 API table is incompatible", __FILE__,
                        __LINE__);
        }
        formats_pk4_index_request_t request{};
        request.header = sdk::header_for<formats_pk4_index_request_t>(FORMATS_PK4_API_VERSION);
        request.archive = archive.data();
        request.archive_size = archive.size();
        request.out_entries = out_entries.data();
        request.out_entry_capacity = out_entries.size();
        formats_pk4_index_result_t result{};
        const abi_status_t status = m_api->index_archive(&request, &result);
        if (status != ABI_STATUS_OK)
        {
            return fail(status, "pk4 index_archive failed", __FILE__, __LINE__);
        }
        return result.entry_count;
    }

    [[nodiscard]] sdk::Result<std::size_t>
    extract_entry(std::span<const std::uint8_t> archive, std::string_view path,
                  std::span<std::uint8_t> out_data) const
    {
        if (!valid())
        {
            return fail(ABI_STATUS_INVALID_STATE, "pk4 API table is incompatible", __FILE__,
                        __LINE__);
        }
        formats_pk4_extract_request_t request{};
        request.header = sdk::header_for<formats_pk4_extract_request_t>(FORMATS_PK4_API_VERSION);
        request.archive = archive.data();
        request.archive_size = archive.size();
        request.path = path.data();
        request.path_size = path.size();
        request.out_data = out_data.data();
        request.out_capacity = out_data.size();
        formats_pk4_extract_result_t result{};
        const abi_status_t status = m_api->extract_entry(&request, &result);
        if (status != ABI_STATUS_OK)
        {
            return fail(status, "pk4 extract_entry failed", __FILE__, __LINE__);
        }
        return result.bytes_written;
    }

    [[nodiscard]] sdk::Result<ManifestV2> validate_manifest_v2(std::string_view toml_text) const
    {
        if (!valid())
        {
            return fail(ABI_STATUS_INVALID_STATE, "pk4 API table is incompatible", __FILE__,
                        __LINE__);
        }
        formats_pk4_manifest_request_t request{};
        request.header = sdk::header_for<formats_pk4_manifest_request_t>(FORMATS_PK4_API_VERSION);
        request.toml_text = toml_text.data();
        request.toml_size = toml_text.size();
        formats_pk4_manifest_result_t result{};
        const abi_status_t status = m_api->validate_manifest_v2(&request, &result);
        if (status != ABI_STATUS_OK)
        {
            return fail(status, "pk4 validate_manifest_v2 failed", __FILE__, __LINE__);
        }
        ManifestV2 out{};
        out.schema = result.schema;
        out.id = result.id;
        out.name = result.name;
        if (result.has_version != 0U)
        {
            out.version = result.version;
        }
        if (result.has_category != 0U)
        {
            out.category = result.category;
        }
        if (result.has_min_engine_version != 0U)
        {
            out.min_engine_version = result.min_engine_version;
        }
        return out;
    }

    [[nodiscard]] sdk::Result<std::size_t>
    encode_save_v2(std::uint32_t flags, std::span<const std::uint8_t> payload,
                   std::span<std::uint8_t> out_envelope) const
    {
        if (!valid())
        {
            return fail(ABI_STATUS_INVALID_STATE, "pk4 API table is incompatible", __FILE__,
                        __LINE__);
        }
        formats_pk4_save_encode_request_t request{};
        request.header =
            sdk::header_for<formats_pk4_save_encode_request_t>(FORMATS_PK4_API_VERSION);
        request.flags = flags;
        request.payload = payload.data();
        request.payload_size = payload.size();
        request.out_envelope = out_envelope.data();
        request.out_capacity = out_envelope.size();
        formats_pk4_save_encode_result_t result{};
        const abi_status_t status = m_api->encode_save_v2(&request, &result);
        if (status != ABI_STATUS_OK)
        {
            return fail(status, "pk4 encode_save_v2 failed", __FILE__, __LINE__);
        }
        return result.bytes_written;
    }

    [[nodiscard]] sdk::Result<SaveVerifyInfo>
    verify_save_v2(std::span<const std::uint8_t> envelope) const
    {
        if (!valid())
        {
            return fail(ABI_STATUS_INVALID_STATE, "pk4 API table is incompatible", __FILE__,
                        __LINE__);
        }
        formats_pk4_save_verify_request_t request{};
        request.header =
            sdk::header_for<formats_pk4_save_verify_request_t>(FORMATS_PK4_API_VERSION);
        request.envelope = envelope.data();
        request.envelope_size = envelope.size();
        formats_pk4_save_verify_result_t result{};
        const abi_status_t status = m_api->verify_save_v2(&request, &result);
        if (status != ABI_STATUS_OK)
        {
            return fail(status, "pk4 verify_save_v2 failed", __FILE__, __LINE__);
        }
        SaveVerifyInfo info{};
        info.valid = result.valid != 0U;
        info.version = result.version;
        info.flags = result.flags;
        info.payload_length = result.payload_length;
        for (std::size_t i = 0U; i < kSha256Bytes; ++i)
        {
            info.sha256[i] = result.sha256[i];
        }
        return info;
    }

    [[nodiscard]] sdk::Result<std::size_t>
    decode_save_v2(std::span<const std::uint8_t> envelope, std::span<std::uint8_t> out_payload,
                   std::uint32_t* out_flags = nullptr) const
    {
        if (!valid())
        {
            return fail(ABI_STATUS_INVALID_STATE, "pk4 API table is incompatible", __FILE__,
                        __LINE__);
        }
        formats_pk4_save_decode_request_t request{};
        request.header =
            sdk::header_for<formats_pk4_save_decode_request_t>(FORMATS_PK4_API_VERSION);
        request.envelope = envelope.data();
        request.envelope_size = envelope.size();
        request.out_payload = out_payload.data();
        request.out_capacity = out_payload.size();
        formats_pk4_save_decode_result_t result{};
        const abi_status_t status = m_api->decode_save_v2(&request, &result);
        if (status != ABI_STATUS_OK)
        {
            return fail(status, "pk4 decode_save_v2 failed", __FILE__, __LINE__);
        }
        if (out_flags != nullptr)
        {
            *out_flags = result.flags;
        }
        return result.bytes_written;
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

    const formats_pk4_api_t* m_api;
    const abi_diagnostic_sink_t* m_diagnostics;
};
} // namespace formats::pk4
