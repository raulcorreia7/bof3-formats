#pragma once

#include "formats/exe/abi.h"
#include <sdk/abi.hpp>

#include <cstddef>
#include <cstdint>
#include <span>
#include <string>
#include <string_view>

namespace formats::exe
{
inline constexpr std::uint32_t kModuleId = 0x100EU;
inline constexpr std::size_t kMagicBytes = FORMATS_EXE_MAGIC_BYTES;
inline constexpr std::size_t kHeaderBytes = FORMATS_EXE_HEADER_BYTES;
inline constexpr std::size_t kMarkerCapacity = FORMATS_EXE_MARKER_CAPACITY;
inline constexpr std::size_t kOverlayHeaderBytes = FORMATS_EXE_OVERLAY_HEADER_BYTES;
inline constexpr std::uint32_t kOverlayMagic = FORMATS_EXE_OVERLAY_MAGIC;
inline constexpr std::uint32_t kOverlayFormatVersion = FORMATS_EXE_OVERLAY_FORMAT_VERSION;
inline constexpr std::uint32_t kScenarioModuleBase = FORMATS_EXE_SCENARIO_MODULE_BASE;
inline constexpr std::uint32_t kScenarioWindowAddr = FORMATS_EXE_SCENARIO_WINDOW_ADDR;
inline constexpr std::uint32_t kScenarioWindowBytes = FORMATS_EXE_SCENARIO_WINDOW_BYTES;

inline bool api_compatible(const formats_exe_api_t* api) noexcept
{
    return api != nullptr &&
           sdk::header_compatible(api->header, FORMATS_EXE_API_VERSION,
                                  sizeof(formats_exe_api_t)) &&
           api->validate_image != nullptr && api->decode_header != nullptr &&
           api->encode_image != nullptr && api->resolve_ram_slice != nullptr &&
           api->read_ram_word != nullptr && api->encode_overlay_header != nullptr &&
           api->decode_overlay_header != nullptr && api->validate_overlay != nullptr;
}

struct ExeHeader
{
    std::uint32_t initial_pc = 0U;
    std::uint32_t initial_gp = 0U;
    std::uint32_t load_address = 0U;
    std::uint32_t text_size = 0U;
    std::uint32_t data_address = 0U;
    std::uint32_t data_size = 0U;
    std::uint32_t bss_address = 0U;
    std::uint32_t bss_size = 0U;
    std::uint32_t sp_base = 0U;
    std::uint32_t sp_offset = 0U;
    std::string marker;
};

struct OverlayHeader
{
    std::uint32_t magic = kOverlayMagic;
    std::uint32_t format_version = kOverlayFormatVersion;
    std::uint32_t overlay_id = 0U;
    std::uint32_t load_address = 0U;
    std::uint32_t text_size = 0U;
    std::uint32_t bss_size = 0U;
    std::uint32_t entry_offset = 0U;
    std::uint32_t flags = 0U;
};

struct ValidationInfo
{
    bool valid = false;
    std::uint32_t payload_offset = 0U;
    std::uint32_t payload_size = 0U;
};

struct RamSlice
{
    std::size_t file_offset = 0U;
    std::size_t length = 0U;
};

class Codec
{
  public:
    explicit Codec(const formats_exe_api_t* api,
                   const abi_diagnostic_sink_t* diagnostics = nullptr) noexcept
        : m_api(api), m_diagnostics(diagnostics)
    {
    }

    [[nodiscard]] bool valid() const noexcept { return api_compatible(m_api); }

    [[nodiscard]] sdk::Result<ValidationInfo>
    validate_image(std::span<const std::uint8_t> data) const
    {
        return call_validate(data, false);
    }

    [[nodiscard]] sdk::Result<ExeHeader> decode_header(std::span<const std::uint8_t> data) const
    {
        if (!valid())
            return fail(ABI_STATUS_INVALID_STATE, "exe API table is incompatible", __FILE__, __LINE__);
        formats_exe_buffer_request_t req{};
        req.header = sdk::header_for<formats_exe_buffer_request_t>(FORMATS_EXE_API_VERSION);
        req.data = data.data();
        req.data_size = data.size();
        formats_exe_header_t res{};
        const abi_status_t st = m_api->decode_header(&req, &res);
        if (st != ABI_STATUS_OK)
            return fail(st, "exe decode_header failed", __FILE__, __LINE__);
        if (!sdk::header_compatible(res.header, FORMATS_EXE_API_VERSION, sizeof(res)))
            return fail(ABI_STATUS_INVALID_STATE, "exe header result incompatible", __FILE__, __LINE__);
        ExeHeader out{res.initial_pc,   res.initial_gp, res.load_address, res.text_size,
                      res.data_address, res.data_size,  res.bss_address,  res.bss_size,
                      res.sp_base,      res.sp_offset,  {}};
        out.marker.assign(res.marker, res.marker_length);
        return out;
    }

    [[nodiscard]] sdk::Result<std::size_t> encode_image(const ExeHeader& hdr,
                                                        std::span<const std::uint8_t> payload,
                                                        std::span<std::uint8_t> out_buffer) const
    {
        if (!valid())
            return fail(ABI_STATUS_INVALID_STATE, "exe API table is incompatible", __FILE__, __LINE__);
        formats_exe_header_t c_hdr = to_c_header(hdr);
        formats_exe_encode_request_t req{};
        req.header = sdk::header_for<formats_exe_encode_request_t>(FORMATS_EXE_API_VERSION);
        req.exe_header = &c_hdr;
        req.payload = payload.data();
        req.payload_size = payload.size();
        req.out_data = out_buffer.data();
        req.out_capacity = out_buffer.size();
        formats_exe_encode_result_t res{};
        const abi_status_t st = m_api->encode_image(&req, &res);
        if (st != ABI_STATUS_OK)
            return fail(st, "exe encode_image failed", __FILE__, __LINE__);
        return res.bytes_written;
    }

    [[nodiscard]] sdk::Result<RamSlice> resolve_ram_slice(std::span<const std::uint8_t> data,
                                                          std::uint32_t ram_address,
                                                          std::size_t length) const
    {
        if (!valid())
            return fail(ABI_STATUS_INVALID_STATE, "exe API table is incompatible", __FILE__, __LINE__);
        formats_exe_slice_request_t req{};
        req.header = sdk::header_for<formats_exe_slice_request_t>(FORMATS_EXE_API_VERSION);
        req.data = data.data();
        req.data_size = data.size();
        req.ram_address = ram_address;
        req.length = length;
        formats_exe_slice_result_t res{};
        const abi_status_t st = m_api->resolve_ram_slice(&req, &res);
        if (st != ABI_STATUS_OK)
            return fail(st, "exe resolve_ram_slice failed", __FILE__, __LINE__);
        return RamSlice{res.file_offset, res.length};
    }

    [[nodiscard]] sdk::Result<std::uint32_t> read_ram_word(std::span<const std::uint8_t> data,
                                                           std::uint32_t ram_address) const
    {
        if (!valid())
            return fail(ABI_STATUS_INVALID_STATE, "exe API table is incompatible", __FILE__, __LINE__);
        formats_exe_slice_request_t req{};
        req.header = sdk::header_for<formats_exe_slice_request_t>(FORMATS_EXE_API_VERSION);
        req.data = data.data();
        req.data_size = data.size();
        req.ram_address = ram_address;
        req.length = sizeof(std::uint32_t);
        formats_exe_slice_result_t res{};
        const abi_status_t st = m_api->read_ram_word(&req, &res);
        if (st != ABI_STATUS_OK)
            return fail(st, "exe read_ram_word failed", __FILE__, __LINE__);
        return res.word_value;
    }

    [[nodiscard]] sdk::Result<std::size_t>
    encode_overlay_header(const OverlayHeader& overlay, std::span<std::uint8_t> out_buffer) const
    {
        if (!valid())
            return fail(ABI_STATUS_INVALID_STATE, "exe API table is incompatible", __FILE__, __LINE__);
        formats_exe_overlay_header_t c_ov{};
        c_ov.header = sdk::header_for<formats_exe_overlay_header_t>(FORMATS_EXE_API_VERSION);
        c_ov.magic = overlay.magic;
        c_ov.format_version = overlay.format_version;
        c_ov.overlay_id = overlay.overlay_id;
        c_ov.load_address = overlay.load_address;
        c_ov.text_size = overlay.text_size;
        c_ov.bss_size = overlay.bss_size;
        c_ov.entry_offset = overlay.entry_offset;
        c_ov.flags = overlay.flags;
        formats_exe_overlay_encode_request_t req{};
        req.header = sdk::header_for<formats_exe_overlay_encode_request_t>(FORMATS_EXE_API_VERSION);
        req.overlay = &c_ov;
        req.out_data = out_buffer.data();
        req.out_capacity = out_buffer.size();
        formats_exe_encode_result_t res{};
        const abi_status_t st = m_api->encode_overlay_header(&req, &res);
        if (st != ABI_STATUS_OK)
            return fail(st, "exe encode_overlay_header failed", __FILE__, __LINE__);
        return res.bytes_written;
    }

    [[nodiscard]] sdk::Result<OverlayHeader>
    decode_overlay_header(std::span<const std::uint8_t> data) const
    {
        if (!valid())
            return fail(ABI_STATUS_INVALID_STATE, "exe API table is incompatible", __FILE__, __LINE__);
        formats_exe_buffer_request_t req{};
        req.header = sdk::header_for<formats_exe_buffer_request_t>(FORMATS_EXE_API_VERSION);
        req.data = data.data();
        req.data_size = data.size();
        formats_exe_overlay_header_t res{};
        const abi_status_t st = m_api->decode_overlay_header(&req, &res);
        if (st != ABI_STATUS_OK)
            return fail(st, "exe decode_overlay_header failed", __FILE__, __LINE__);
        return OverlayHeader{res.magic,        res.format_version, res.overlay_id,
                             res.load_address, res.text_size,      res.bss_size,
                             res.entry_offset, res.flags};
    }

    [[nodiscard]] sdk::Result<ValidationInfo>
    validate_overlay(std::span<const std::uint8_t> data) const
    {
        return call_validate(data, true);
    }

  private:
    [[nodiscard]] sdk::Result<ValidationInfo> call_validate(std::span<const std::uint8_t> data,
                                                            bool overlay) const
    {
        if (!valid())
            return fail(ABI_STATUS_INVALID_STATE, "exe API table is incompatible", __FILE__, __LINE__);
        formats_exe_buffer_request_t req{};
        req.header = sdk::header_for<formats_exe_buffer_request_t>(FORMATS_EXE_API_VERSION);
        req.data = data.data();
        req.data_size = data.size();
        formats_exe_validate_result_t res{};
        const abi_status_t st =
            overlay ? m_api->validate_overlay(&req, &res) : m_api->validate_image(&req, &res);
        if (st != ABI_STATUS_OK)
            return fail(st, overlay ? "exe validate_overlay failed" : "exe validate_image failed",
                        __FILE__, __LINE__);
        if (!sdk::header_compatible(res.header, FORMATS_EXE_API_VERSION, sizeof(res)))
            return fail(ABI_STATUS_INVALID_STATE, "exe validate result header incompatible",
                        __FILE__, __LINE__);
        return ValidationInfo{res.valid != 0U, res.payload_offset, res.payload_size};
    }

    static formats_exe_header_t to_c_header(const ExeHeader& hdr) noexcept
    {
        formats_exe_header_t out{};
        out.header = sdk::header_for<formats_exe_header_t>(FORMATS_EXE_API_VERSION);
        out.initial_pc = hdr.initial_pc;
        out.initial_gp = hdr.initial_gp;
        out.load_address = hdr.load_address;
        out.text_size = hdr.text_size;
        out.data_address = hdr.data_address;
        out.data_size = hdr.data_size;
        out.bss_address = hdr.bss_address;
        out.bss_size = hdr.bss_size;
        out.sp_base = hdr.sp_base;
        out.sp_offset = hdr.sp_offset;
        const std::size_t n = hdr.marker.size() < kMarkerCapacity ? hdr.marker.size() : kMarkerCapacity;
        for (std::size_t i = 0U; i < n; ++i)
            out.marker[i] = hdr.marker[i];
        out.marker_length = static_cast<std::uint32_t>(n);
        return out;
    }

    [[nodiscard]] std::unexpected<sdk::Error> fail(abi_status_t status, std::string_view message,
                                                   const char* file,
                                                   std::uint32_t line) const noexcept
    {
        sdk::emit_diagnostic(m_diagnostics, ABI_SEVERITY_ERROR, status, kModuleId, message, 0, file,
                             line);
        return std::unexpected(sdk::Error{status, sdk::status_text(status)});
    }

    const formats_exe_api_t* m_api;
    const abi_diagnostic_sink_t* m_diagnostics;
};
} // namespace formats::exe
