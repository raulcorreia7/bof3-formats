#pragma once

#include <formats/disc/abi.h>

#include <cstddef>
#include <cstdint>
#include <string_view>

namespace formats::disc::detail
{
inline bool RequestValid(const abi_header_t* header, std::size_t minimum_size) noexcept
{
    return abi_header_compatible(header, FORMATS_DISC_API_VERSION,
                                 static_cast<std::uint32_t>(minimum_size)) != 0;
}

template <typename Result> void InitResultHeader(Result* result) noexcept
{
    *result = Result{};
    result->header.abi_version = FORMATS_DISC_API_VERSION;
    result->header.struct_size = static_cast<std::uint32_t>(sizeof(Result));
}

inline std::uint16_t ReadBe16(const std::uint8_t* p) noexcept
{
    return static_cast<std::uint16_t>((static_cast<std::uint16_t>(p[0]) << 8U) | p[1]);
}

inline std::uint16_t ReadLe16(const std::uint8_t* p) noexcept
{
    return static_cast<std::uint16_t>(p[0] | (static_cast<std::uint16_t>(p[1]) << 8U));
}

inline std::uint32_t ReadLe32(const std::uint8_t* p) noexcept
{
    return static_cast<std::uint32_t>(p[0]) | (static_cast<std::uint32_t>(p[1]) << 8U) |
           (static_cast<std::uint32_t>(p[2]) << 16U) |
           (static_cast<std::uint32_t>(p[3]) << 24U);
}

inline std::uint32_t ReadBe32(const std::uint8_t* p) noexcept
{
    return (static_cast<std::uint32_t>(p[0]) << 24U) |
           (static_cast<std::uint32_t>(p[1]) << 16U) |
           (static_cast<std::uint32_t>(p[2]) << 8U) | static_cast<std::uint32_t>(p[3]);
}

inline void WriteLe32(std::uint8_t* p, std::uint32_t value) noexcept
{
    p[0] = static_cast<std::uint8_t>(value & 0xFFU);
    p[1] = static_cast<std::uint8_t>((value >> 8U) & 0xFFU);
    p[2] = static_cast<std::uint8_t>((value >> 16U) & 0xFFU);
    p[3] = static_cast<std::uint8_t>((value >> 24U) & 0xFFU);
}

inline bool AsciiEqIgnoreCase(std::string_view a, std::string_view b) noexcept
{
    if (a.size() != b.size())
    {
        return false;
    }
    for (std::size_t i = 0; i < a.size(); ++i)
    {
        auto ca = static_cast<unsigned char>(a[i]);
        auto cb = static_cast<unsigned char>(b[i]);
        if (ca >= 'a' && ca <= 'z')
        {
            ca = static_cast<unsigned char>(ca - ('a' - 'A'));
        }
        if (cb >= 'a' && cb <= 'z')
        {
            cb = static_cast<unsigned char>(cb - ('a' - 'A'));
        }
        if (ca != cb)
        {
            return false;
        }
    }
    return true;
}

abi_status_t DecodeDirRecord(const std::uint8_t* data, std::size_t size,
                             std::uint32_t& out_len, bool& out_empty,
                             formats_disc_iso_entry_t& entry) noexcept;

abi_status_t LbaToMsfImpl(const formats_disc_lba_to_msf_request_t* request,
                          formats_disc_lba_to_msf_result_t* result) noexcept;
abi_status_t MsfToLbaImpl(const formats_disc_msf_to_lba_request_t* request,
                          formats_disc_msf_to_lba_result_t* result) noexcept;
abi_status_t ValidateSectorImpl(const formats_disc_sector_validate_request_t* request,
                                formats_disc_sector_validate_result_t* result) noexcept;
abi_status_t SealSectorImpl(const formats_disc_sector_request_t* request) noexcept;
abi_status_t ReadSectorImpl(const formats_disc_read_sector_request_t* request,
                            formats_disc_read_sector_result_t* result) noexcept;
abi_status_t ParseCueImpl(const formats_disc_cue_parse_request_t* request,
                          formats_disc_cue_parse_result_t* result) noexcept;
abi_status_t ParsePvdImpl(const formats_disc_pvd_request_t* request,
                          formats_disc_pvd_result_t* result) noexcept;
abi_status_t ParseDirRecordImpl(const formats_disc_dir_record_request_t* request,
                                formats_disc_dir_record_result_t* result) noexcept;
abi_status_t LookupPathImpl(const formats_disc_lookup_request_t* request,
                            formats_disc_lookup_result_t* result) noexcept;
} // namespace formats::disc::detail
