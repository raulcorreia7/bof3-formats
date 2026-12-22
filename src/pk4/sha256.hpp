#pragma once

#include <formats/pk4/abi.h>

#include <array>
#include <cstddef>
#include <cstdint>

namespace formats::pk4::detail
{
constexpr std::size_t kSha256BlockBytes = 64U;
constexpr std::size_t kSha256StateWords = 8U;

struct Sha256Context
{
    std::array<std::uint32_t, kSha256StateWords> state{};
    std::uint64_t bit_count = 0U;
    std::array<std::uint8_t, kSha256BlockBytes> buffer{};
    std::size_t buffer_len = 0U;
};

void sha256_init(Sha256Context& ctx) noexcept;
void sha256_update(Sha256Context& ctx, const std::uint8_t* data, std::size_t len) noexcept;
void sha256_final(Sha256Context& ctx, std::uint8_t out[FORMATS_PK4_SHA256_BYTES]) noexcept;
void sha256_compute(const std::uint8_t* data, std::size_t len,
                    std::uint8_t out[FORMATS_PK4_SHA256_BYTES]) noexcept;

std::uint32_t crc32_compute(const std::uint8_t* data, std::size_t len) noexcept;

std::uint16_t read_le16(const std::uint8_t* p) noexcept;
std::uint32_t read_le32(const std::uint8_t* p) noexcept;
void write_le16(std::uint8_t* p, std::uint16_t v) noexcept;
void write_le32(std::uint8_t* p, std::uint32_t v) noexcept;

abi_status_t build_archive_impl(const formats_pk4_build_request_t* req,
                                formats_pk4_build_result_t* res) noexcept;
abi_status_t index_archive_impl(const formats_pk4_index_request_t* req,
                                formats_pk4_index_result_t* res) noexcept;
abi_status_t extract_entry_impl(const formats_pk4_extract_request_t* req,
                                formats_pk4_extract_result_t* res) noexcept;
abi_status_t validate_manifest_impl(const formats_pk4_manifest_request_t* req,
                                    formats_pk4_manifest_result_t* res) noexcept;
} // namespace formats::pk4::detail
