#pragma once

#include <formats/disc/abi.h>
#include <sdk/abi.hpp>

#include <cstdint>
#include <span>
#include <string_view>

namespace formats::disc
{
inline constexpr std::uint32_t kModuleId = 0x100BU;
inline constexpr std::size_t kRawSectorBytes = FORMATS_DISC_RAW_SECTOR_BYTES;
inline constexpr std::size_t kXaSectorBytes = FORMATS_DISC_XA_SECTOR_BYTES;
inline constexpr std::size_t kIsoSectorBytes = FORMATS_DISC_ISO_SECTOR_BYTES;
inline constexpr std::uint32_t kSectorsPerSecond = FORMATS_DISC_SECTORS_PER_SECOND;
inline constexpr std::uint32_t kLeadInSectors = FORMATS_DISC_LEAD_IN_SECTORS;

inline bool api_compatible(const formats_disc_api_t* api) noexcept
{
    return api != nullptr &&
           sdk::header_compatible(api->header, FORMATS_DISC_API_VERSION,
                                  sizeof(formats_disc_api_t)) &&
           api->lba_to_msf != nullptr && api->msf_to_lba != nullptr &&
           api->validate_sector != nullptr && api->seal_sector != nullptr &&
           api->read_sector != nullptr && api->parse_cue != nullptr &&
           api->parse_pvd != nullptr && api->parse_dir_record != nullptr &&
           api->lookup_path != nullptr;
}

class Codec
{
  public:
    explicit Codec(const formats_disc_api_t* api,
                   const abi_diagnostic_sink_t* diagnostics = nullptr) noexcept
        : m_api(api), m_diagnostics(diagnostics)
    {
    }

    [[nodiscard]] bool valid() const noexcept { return api_compatible(m_api); }

    [[nodiscard]] sdk::Result<formats_disc_msf_t> lba_to_msf(std::uint32_t lba,
                                                             bool encode_bcd = false) const
    {
        if (!valid())
        {
            return fail(ABI_STATUS_INVALID_STATE, "disc API table is incompatible", __FILE__,
                        __LINE__);
        }
        formats_disc_lba_to_msf_request_t req{};
        req.header = sdk::header_for<formats_disc_lba_to_msf_request_t>(FORMATS_DISC_API_VERSION);
        req.lba = lba;
        req.encode_bcd = encode_bcd ? 1U : 0U;
        formats_disc_lba_to_msf_result_t res{};
        const abi_status_t status = m_api->lba_to_msf(&req, &res);
        if (status != ABI_STATUS_OK)
        {
            return fail(status, "disc lba_to_msf failed", __FILE__, __LINE__);
        }
        if (!sdk::header_compatible(res.header, FORMATS_DISC_API_VERSION, sizeof(res)))
        {
            return fail(ABI_STATUS_INVALID_STATE, "disc lba_to_msf result incompatible", __FILE__,
                        __LINE__);
        }
        return res.msf;
    }

    [[nodiscard]] sdk::Result<std::uint32_t> msf_to_lba(formats_disc_msf_t msf) const
    {
        if (!valid())
        {
            return fail(ABI_STATUS_INVALID_STATE, "disc API table is incompatible", __FILE__,
                        __LINE__);
        }
        formats_disc_msf_to_lba_request_t req{};
        req.header = sdk::header_for<formats_disc_msf_to_lba_request_t>(FORMATS_DISC_API_VERSION);
        req.msf = msf;
        formats_disc_msf_to_lba_result_t res{};
        const abi_status_t status = m_api->msf_to_lba(&req, &res);
        if (status != ABI_STATUS_OK)
        {
            return fail(status, "disc msf_to_lba failed", __FILE__, __LINE__);
        }
        if (!sdk::header_compatible(res.header, FORMATS_DISC_API_VERSION, sizeof(res)))
        {
            return fail(ABI_STATUS_INVALID_STATE, "disc msf_to_lba result incompatible", __FILE__,
                        __LINE__);
        }
        return res.lba;
    }

    [[nodiscard]] sdk::Result<formats_disc_sector_validate_result_t>
    validate_sector(std::span<const std::uint8_t> sector) const
    {
        if (!valid())
        {
            return fail(ABI_STATUS_INVALID_STATE, "disc API table is incompatible", __FILE__,
                        __LINE__);
        }
        formats_disc_sector_validate_request_t req{};
        req.header =
            sdk::header_for<formats_disc_sector_validate_request_t>(FORMATS_DISC_API_VERSION);
        req.sector = sector.data();
        req.sector_size = sector.size();
        formats_disc_sector_validate_result_t res{};
        const abi_status_t status = m_api->validate_sector(&req, &res);
        if (status != ABI_STATUS_OK)
        {
            return fail(status, "disc validate_sector failed", __FILE__, __LINE__);
        }
        if (!sdk::header_compatible(res.header, FORMATS_DISC_API_VERSION, sizeof(res)))
        {
            return fail(ABI_STATUS_INVALID_STATE, "disc validate_sector result incompatible",
                        __FILE__, __LINE__);
        }
        return res;
    }

    [[nodiscard]] sdk::Result<void> seal_sector(std::span<std::uint8_t> sector) const
    {
        if (!valid())
        {
            return fail(ABI_STATUS_INVALID_STATE, "disc API table is incompatible", __FILE__,
                        __LINE__);
        }
        formats_disc_sector_request_t req{};
        req.header = sdk::header_for<formats_disc_sector_request_t>(FORMATS_DISC_API_VERSION);
        req.sector = sector.data();
        req.sector_size = sector.size();
        const abi_status_t status = m_api->seal_sector(&req);
        if (status != ABI_STATUS_OK)
        {
            return fail(status, "disc seal_sector failed", __FILE__, __LINE__);
        }
        return {};
    }

    [[nodiscard]] sdk::Result<formats_disc_read_sector_result_t>
    read_sector(std::span<const std::uint8_t> image, std::uint32_t lba,
                std::span<std::uint8_t> out_data, bool include_subheader = false) const
    {
        if (!valid())
        {
            return fail(ABI_STATUS_INVALID_STATE, "disc API table is incompatible", __FILE__,
                        __LINE__);
        }
        formats_disc_read_sector_request_t req{};
        req.header = sdk::header_for<formats_disc_read_sector_request_t>(FORMATS_DISC_API_VERSION);
        req.image = image.data();
        req.image_size = image.size();
        req.lba = lba;
        req.include_subheader = include_subheader ? 1U : 0U;
        req.out_data = out_data.data();
        req.out_capacity = out_data.size();
        formats_disc_read_sector_result_t res{};
        const abi_status_t status = m_api->read_sector(&req, &res);
        if (status != ABI_STATUS_OK)
        {
            return fail(status, "disc read_sector failed", __FILE__, __LINE__);
        }
        if (!sdk::header_compatible(res.header, FORMATS_DISC_API_VERSION, sizeof(res)))
        {
            return fail(ABI_STATUS_INVALID_STATE, "disc read_sector result incompatible", __FILE__,
                        __LINE__);
        }
        return res;
    }

    [[nodiscard]] sdk::Result<formats_disc_cue_parse_result_t>
    parse_cue(std::string_view text, std::span<formats_disc_cue_track_t> tracks = {}) const
    {
        if (!valid())
        {
            return fail(ABI_STATUS_INVALID_STATE, "disc API table is incompatible", __FILE__,
                        __LINE__);
        }
        formats_disc_cue_parse_request_t req{};
        req.header = sdk::header_for<formats_disc_cue_parse_request_t>(FORMATS_DISC_API_VERSION);
        req.text = text.data();
        req.text_size = text.size();
        req.tracks = tracks.data();
        req.track_capacity = tracks.size();
        formats_disc_cue_parse_result_t res{};
        const abi_status_t status = m_api->parse_cue(&req, &res);
        if (status != ABI_STATUS_OK)
        {
            return fail(status, "disc parse_cue failed", __FILE__, __LINE__);
        }
        if (!sdk::header_compatible(res.header, FORMATS_DISC_API_VERSION, sizeof(res)))
        {
            return fail(ABI_STATUS_INVALID_STATE, "disc parse_cue result incompatible", __FILE__,
                        __LINE__);
        }
        return res;
    }

    [[nodiscard]] sdk::Result<formats_disc_pvd_result_t>
    parse_pvd(std::span<const std::uint8_t> data) const
    {
        if (!valid())
        {
            return fail(ABI_STATUS_INVALID_STATE, "disc API table is incompatible", __FILE__,
                        __LINE__);
        }
        formats_disc_pvd_request_t req{};
        req.header = sdk::header_for<formats_disc_pvd_request_t>(FORMATS_DISC_API_VERSION);
        req.data = data.data();
        req.data_size = data.size();
        formats_disc_pvd_result_t res{};
        const abi_status_t status = m_api->parse_pvd(&req, &res);
        if (status != ABI_STATUS_OK)
        {
            return fail(status, "disc parse_pvd failed", __FILE__, __LINE__);
        }
        if (!sdk::header_compatible(res.header, FORMATS_DISC_API_VERSION, sizeof(res)))
        {
            return fail(ABI_STATUS_INVALID_STATE, "disc parse_pvd result incompatible", __FILE__,
                        __LINE__);
        }
        return res;
    }

    [[nodiscard]] sdk::Result<formats_disc_dir_record_result_t>
    parse_dir_record(std::span<const std::uint8_t> data) const
    {
        if (!valid())
        {
            return fail(ABI_STATUS_INVALID_STATE, "disc API table is incompatible", __FILE__,
                        __LINE__);
        }
        formats_disc_dir_record_request_t req{};
        req.header = sdk::header_for<formats_disc_dir_record_request_t>(FORMATS_DISC_API_VERSION);
        req.data = data.data();
        req.data_size = data.size();
        formats_disc_dir_record_result_t res{};
        const abi_status_t status = m_api->parse_dir_record(&req, &res);
        if (status != ABI_STATUS_OK)
        {
            return fail(status, "disc parse_dir_record failed", __FILE__, __LINE__);
        }
        if (!sdk::header_compatible(res.header, FORMATS_DISC_API_VERSION, sizeof(res)))
        {
            return fail(ABI_STATUS_INVALID_STATE, "disc parse_dir_record result incompatible",
                        __FILE__, __LINE__);
        }
        return res;
    }

    [[nodiscard]] sdk::Result<formats_disc_iso_entry_t>
    lookup_path(std::span<const std::uint8_t> image, std::string_view path) const
    {
        if (!valid())
        {
            return fail(ABI_STATUS_INVALID_STATE, "disc API table is incompatible", __FILE__,
                        __LINE__);
        }
        formats_disc_lookup_request_t req{};
        req.header = sdk::header_for<formats_disc_lookup_request_t>(FORMATS_DISC_API_VERSION);
        req.image = image.data();
        req.image_size = image.size();
        req.path = path.data();
        req.path_size = path.size();
        formats_disc_lookup_result_t res{};
        const abi_status_t status = m_api->lookup_path(&req, &res);
        if (status != ABI_STATUS_OK)
        {
            return fail(status, "disc lookup_path failed", __FILE__, __LINE__);
        }
        if (!sdk::header_compatible(res.header, FORMATS_DISC_API_VERSION, sizeof(res)))
        {
            return fail(ABI_STATUS_INVALID_STATE, "disc lookup_path result incompatible", __FILE__,
                        __LINE__);
        }
        return res.entry;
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

    const formats_disc_api_t* m_api;
    const abi_diagnostic_sink_t* m_diagnostics;
};
} // namespace formats::disc
