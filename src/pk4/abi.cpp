#include "formats/pk4/abi.h"
#include "sha256.hpp"

#include <cstddef>
#include <cstdint>
#include <cstring>

namespace
{
constexpr std::size_t kSaveMagicOffset = 0x00U;
constexpr std::size_t kSaveVersionOffset = 0x04U;
constexpr std::size_t kSaveHeaderSizeOffset = 0x06U;
constexpr std::size_t kSaveFlagsOffset = 0x08U;
constexpr std::size_t kSavePayloadLenOffset = 0x0CU;
constexpr std::size_t kSaveDigestOffset = 0x10U;

using formats::pk4::detail::read_le16;
using formats::pk4::detail::read_le32;
using formats::pk4::detail::sha256_compute;
using formats::pk4::detail::write_le16;
using formats::pk4::detail::write_le32;

bool RequestValid(const abi_header_t* header, std::size_t minimum_size) noexcept
{
    return abi_header_compatible(header, FORMATS_PK4_API_VERSION,
                                 static_cast<std::uint32_t>(minimum_size)) != 0;
}

template <typename ResultT> void InitHeader(ResultT* result) noexcept
{
    *result = ResultT{};
    result->header.abi_version = FORMATS_PK4_API_VERSION;
    result->header.struct_size = static_cast<std::uint32_t>(sizeof(ResultT));
}

bool DigestEqual(const std::uint8_t* a, const std::uint8_t* b) noexcept
{
    std::uint8_t diff = 0U;
    for (std::size_t i = 0U; i < FORMATS_PK4_SHA256_BYTES; ++i)
    {
        diff = static_cast<std::uint8_t>(diff | (a[i] ^ b[i]));
    }
    return diff == 0U;
}

abi_status_t Sha256Impl(const formats_pk4_sha256_request_t* req,
                        formats_pk4_sha256_result_t* res) noexcept
{
    if (res == nullptr || req == nullptr || !RequestValid(&req->header, sizeof(*req)) ||
        (req->data == nullptr && req->data_size > 0U))
    {
        return ABI_STATUS_INVALID_ARGUMENT;
    }
    InitHeader(res);
    sha256_compute(req->data, req->data_size, res->digest);
    return ABI_STATUS_OK;
}

abi_status_t BuildArchiveImpl(const formats_pk4_build_request_t* req,
                              formats_pk4_build_result_t* res) noexcept
{
    if (res == nullptr || req == nullptr || !RequestValid(&req->header, sizeof(*req)))
    {
        return ABI_STATUS_INVALID_ARGUMENT;
    }
    InitHeader(res);
    return formats::pk4::detail::build_archive_impl(req, res);
}

abi_status_t IndexArchiveImpl(const formats_pk4_index_request_t* req,
                              formats_pk4_index_result_t* res) noexcept
{
    if (res == nullptr || req == nullptr || !RequestValid(&req->header, sizeof(*req)))
    {
        return ABI_STATUS_INVALID_ARGUMENT;
    }
    InitHeader(res);
    return formats::pk4::detail::index_archive_impl(req, res);
}

abi_status_t ExtractEntryImpl(const formats_pk4_extract_request_t* req,
                              formats_pk4_extract_result_t* res) noexcept
{
    if (res == nullptr || req == nullptr || !RequestValid(&req->header, sizeof(*req)))
    {
        return ABI_STATUS_INVALID_ARGUMENT;
    }
    InitHeader(res);
    return formats::pk4::detail::extract_entry_impl(req, res);
}

abi_status_t ValidateManifestImpl(const formats_pk4_manifest_request_t* req,
                                  formats_pk4_manifest_result_t* res) noexcept
{
    if (res == nullptr || req == nullptr || !RequestValid(&req->header, sizeof(*req)))
    {
        return ABI_STATUS_INVALID_ARGUMENT;
    }
    InitHeader(res);
    return formats::pk4::detail::validate_manifest_impl(req, res);
}

abi_status_t EncodeSaveV2Impl(const formats_pk4_save_encode_request_t* req,
                              formats_pk4_save_encode_result_t* res) noexcept
{
    if (res == nullptr || req == nullptr || !RequestValid(&req->header, sizeof(*req)) ||
        (req->payload == nullptr && req->payload_size > 0U))
    {
        return ABI_STATUS_INVALID_ARGUMENT;
    }
    if ((req->flags & ~FORMATS_PK4_SAVE_KNOWN_FLAGS_MASK) != 0U)
    {
        return ABI_STATUS_UNSUPPORTED;
    }
    if (req->payload_size > (FORMATS_PK4_MAX_ARCHIVE_BYTES - FORMATS_PK4_SAVE_V2_HEADER_BYTES))
    {
        return ABI_STATUS_INVALID_ARGUMENT;
    }
    InitHeader(res);
    const std::size_t required = FORMATS_PK4_SAVE_V2_HEADER_BYTES + req->payload_size;
    res->required_bytes = required;
    sha256_compute(req->payload, req->payload_size, res->sha256);
    if (req->out_envelope == nullptr || req->out_capacity < required)
    {
        return ABI_STATUS_BUFFER_TOO_SMALL;
    }
    write_le32(req->out_envelope + kSaveMagicOffset, FORMATS_PK4_SAVE_V2_MAGIC);
    write_le16(req->out_envelope + kSaveVersionOffset,
               static_cast<std::uint16_t>(FORMATS_PK4_SAVE_V2_VERSION));
    write_le16(req->out_envelope + kSaveHeaderSizeOffset,
               static_cast<std::uint16_t>(FORMATS_PK4_SAVE_V2_HEADER_BYTES));
    write_le32(req->out_envelope + kSaveFlagsOffset, req->flags);
    write_le32(req->out_envelope + kSavePayloadLenOffset,
               static_cast<std::uint32_t>(req->payload_size));
    std::memcpy(req->out_envelope + kSaveDigestOffset, res->sha256, FORMATS_PK4_SHA256_BYTES);
    if (req->payload_size > 0U)
    {
        std::memcpy(req->out_envelope + FORMATS_PK4_SAVE_V2_HEADER_BYTES, req->payload,
                    req->payload_size);
    }
    res->bytes_written = required;
    return ABI_STATUS_OK;
}

abi_status_t VerifySaveHeaderAndDigest(const std::uint8_t* env, std::size_t env_size,
                                       std::uint32_t& out_version, std::uint32_t& out_flags,
                                       std::uint32_t& out_len,
                                       std::uint8_t out_digest[FORMATS_PK4_SHA256_BYTES]) noexcept
{
    if (env == nullptr || env_size < FORMATS_PK4_SAVE_V2_HEADER_BYTES)
    {
        return ABI_STATUS_CORRUPT_DATA;
    }
    if (read_le32(env + kSaveMagicOffset) != FORMATS_PK4_SAVE_V2_MAGIC)
    {
        return ABI_STATUS_CORRUPT_DATA;
    }
    const std::uint16_t version = read_le16(env + kSaveVersionOffset);
    const std::uint16_t header_size = read_le16(env + kSaveHeaderSizeOffset);
    if (version != FORMATS_PK4_SAVE_V2_VERSION)
    {
        return ABI_STATUS_UNSUPPORTED;
    }
    if (header_size != FORMATS_PK4_SAVE_V2_HEADER_BYTES)
    {
        return ABI_STATUS_CORRUPT_DATA;
    }
    const std::uint32_t flags = read_le32(env + kSaveFlagsOffset);
    if ((flags & ~FORMATS_PK4_SAVE_KNOWN_FLAGS_MASK) != 0U)
    {
        return ABI_STATUS_UNSUPPORTED;
    }
    const std::uint32_t payload_len = read_le32(env + kSavePayloadLenOffset);
    if (FORMATS_PK4_SAVE_V2_HEADER_BYTES + static_cast<std::size_t>(payload_len) != env_size)
    {
        return ABI_STATUS_CORRUPT_DATA;
    }
    sha256_compute(env + FORMATS_PK4_SAVE_V2_HEADER_BYTES, payload_len, out_digest);
    if (!DigestEqual(out_digest, env + kSaveDigestOffset))
    {
        return ABI_STATUS_CORRUPT_DATA;
    }
    out_version = version;
    out_flags = flags;
    out_len = payload_len;
    return ABI_STATUS_OK;
}

abi_status_t VerifySaveV2Impl(const formats_pk4_save_verify_request_t* req,
                              formats_pk4_save_verify_result_t* res) noexcept
{
    if (res == nullptr || req == nullptr || !RequestValid(&req->header, sizeof(*req)))
    {
        return ABI_STATUS_INVALID_ARGUMENT;
    }
    InitHeader(res);
    const abi_status_t st = VerifySaveHeaderAndDigest(
        req->envelope, req->envelope_size, res->version, res->flags, res->payload_length,
        res->sha256);
    if (st != ABI_STATUS_OK)
    {
        res->valid = 0U;
        return st;
    }
    res->valid = 1U;
    return ABI_STATUS_OK;
}

abi_status_t DecodeSaveV2Impl(const formats_pk4_save_decode_request_t* req,
                              formats_pk4_save_decode_result_t* res) noexcept
{
    if (res == nullptr || req == nullptr || !RequestValid(&req->header, sizeof(*req)))
    {
        return ABI_STATUS_INVALID_ARGUMENT;
    }
    InitHeader(res);
    std::uint32_t version = 0U;
    std::uint32_t payload_len = 0U;
    const abi_status_t st = VerifySaveHeaderAndDigest(
        req->envelope, req->envelope_size, version, res->flags, payload_len, res->sha256);
    if (st != ABI_STATUS_OK)
    {
        return st;
    }
    res->required_bytes = payload_len;
    if (payload_len > 0U && (req->out_payload == nullptr || req->out_capacity < payload_len))
    {
        return ABI_STATUS_BUFFER_TOO_SMALL;
    }
    if (payload_len > 0U)
    {
        std::memcpy(req->out_payload, req->envelope + FORMATS_PK4_SAVE_V2_HEADER_BYTES,
                    payload_len);
    }
    res->bytes_written = payload_len;
    return ABI_STATUS_OK;
}

constexpr formats_pk4_api_t kApi = {
    .header = {.abi_version = FORMATS_PK4_API_VERSION,
               .struct_size = static_cast<std::uint32_t>(sizeof(formats_pk4_api_t))},
    .sha256 = &Sha256Impl,
    .build_archive = &BuildArchiveImpl,
    .index_archive = &IndexArchiveImpl,
    .extract_entry = &ExtractEntryImpl,
    .validate_manifest_v2 = &ValidateManifestImpl,
    .encode_save_v2 = &EncodeSaveV2Impl,
    .verify_save_v2 = &VerifySaveV2Impl,
    .decode_save_v2 = &DecodeSaveV2Impl,
};
} // namespace

extern "C" FORMATS_PK4_PUBLIC const formats_pk4_api_t* formats_pk4_api(void)
{
    return &kApi;
}
