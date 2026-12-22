#pragma once

#include "formats/character/abi.h"
#include <sdk/abi.hpp>

#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>
#include <vector>

namespace formats::character
{
inline constexpr std::uint32_t kModuleId = 0x1010U;
inline constexpr std::uint32_t kMagic = FORMATS_CHARACTER_MAGIC;
inline constexpr std::uint16_t kFormatVersion = FORMATS_CHARACTER_FORMAT_VERSION;
inline constexpr std::uint16_t kSectionCount = FORMATS_CHARACTER_SECTION_COUNT;
inline constexpr std::uint32_t kLoadAddress = FORMATS_CHARACTER_LOAD_ADDRESS;
inline constexpr std::size_t kHeaderBytes = FORMATS_CHARACTER_HEADER_BYTES;
inline constexpr std::size_t kVramWidth = FORMATS_CHARACTER_VRAM_WIDTH;
inline constexpr std::size_t kVramHeight = FORMATS_CHARACTER_VRAM_HEIGHT;
inline constexpr std::size_t kUploadSide = FORMATS_CHARACTER_UPLOAD_SIDE;
inline constexpr std::size_t kWindowTilePx = FORMATS_CHARACTER_WINDOW_TILE_PX;

inline bool api_compatible(const formats_character_api_t* api) noexcept
{
    return api != nullptr &&
           sdk::header_compatible(api->header, FORMATS_CHARACTER_API_VERSION,
                                  sizeof(formats_character_api_t)) &&
           api->validate_bundle != nullptr && api->encode_bundle != nullptr &&
           api->decode_bundle != nullptr && api->lookup_anim != nullptr &&
           api->lookup_frame != nullptr && api->compute_vram_coords != nullptr &&
           api->compute_window_rect != nullptr;
}

struct Bundle
{
    formats_character_bundle_desc_t desc{};
    std::vector<formats_character_vram_rect_t> vram_rects;
    std::vector<formats_character_clut_entry_t> cluts;
    std::vector<formats_character_anim_entry_t> anims;
    std::vector<formats_character_frame_t> frames;
};

struct AnimLookup
{
    std::uint32_t array_index = 0U;
    formats_character_anim_entry_t anim{};
};

struct FrameLookup
{
    std::uint32_t array_index = 0U;
    formats_character_frame_t frame{};
};

class Codec
{
  public:
    explicit Codec(const formats_character_api_t* api,
                   const abi_diagnostic_sink_t* diagnostics = nullptr) noexcept
        : m_api(api), m_diagnostics(diagnostics)
    {
    }

    [[nodiscard]] bool valid() const noexcept { return api_compatible(m_api); }

    [[nodiscard]] sdk::Result<formats_character_bundle_desc_t>
    validate_bundle(std::span<const std::uint8_t> data) const
    {
        if (!valid())
        {
            return fail(ABI_STATUS_INVALID_STATE, "character API table is incompatible", __FILE__,
                        __LINE__);
        }
        formats_character_buffer_request_t req{};
        req.header =
            sdk::header_for<formats_character_buffer_request_t>(FORMATS_CHARACTER_API_VERSION);
        req.data = data.data();
        req.data_size = data.size();
        formats_character_bundle_desc_t out{};
        const abi_status_t status = m_api->validate_bundle(&req, &out);
        if (status != ABI_STATUS_OK)
        {
            return fail(status, "character validate_bundle failed", __FILE__, __LINE__);
        }
        return out;
    }

    [[nodiscard]] sdk::Result<std::size_t> encode_bundle(const Bundle& bundle,
                                                         std::span<std::uint8_t> out_buffer) const
    {
        if (!valid())
        {
            return fail(ABI_STATUS_INVALID_STATE, "character API table is incompatible", __FILE__,
                        __LINE__);
        }
        formats_character_bundle_desc_t desc = bundle.desc;
        desc.header =
            sdk::header_for<formats_character_bundle_desc_t>(FORMATS_CHARACTER_API_VERSION);
        desc.format_version = kFormatVersion;
        desc.vram_rect_count = static_cast<std::uint16_t>(bundle.vram_rects.size());
        desc.clut_count = static_cast<std::uint16_t>(bundle.cluts.size());
        desc.anim_count = static_cast<std::uint16_t>(bundle.anims.size());
        desc.frame_count = static_cast<std::uint16_t>(bundle.frames.size());
        formats_character_encode_request_t req{};
        req.header =
            sdk::header_for<formats_character_encode_request_t>(FORMATS_CHARACTER_API_VERSION);
        req.desc = &desc;
        req.vram_rects = bundle.vram_rects.data();
        req.vram_rect_count = bundle.vram_rects.size();
        req.cluts = bundle.cluts.data();
        req.clut_count = bundle.cluts.size();
        req.anims = bundle.anims.data();
        req.anim_count = bundle.anims.size();
        req.frames = bundle.frames.data();
        req.frame_count = bundle.frames.size();
        req.out_data = out_buffer.data();
        req.out_capacity = out_buffer.size();
        formats_character_encode_result_t res{};
        const abi_status_t status = m_api->encode_bundle(&req, &res);
        if (status != ABI_STATUS_OK)
        {
            return fail(status, "character encode_bundle failed", __FILE__, __LINE__);
        }
        return res.bytes_written;
    }

    [[nodiscard]] sdk::Result<Bundle> decode_bundle(std::span<const std::uint8_t> data) const
    {
        auto desc = validate_bundle(data);
        if (!desc.has_value())
        {
            return std::unexpected(desc.error());
        }
        Bundle out{};
        out.vram_rects.resize(desc->vram_rect_count);
        out.cluts.resize(desc->clut_count);
        out.anims.resize(desc->anim_count);
        out.frames.resize(desc->frame_count);
        formats_character_decode_request_t req{};
        req.header =
            sdk::header_for<formats_character_decode_request_t>(FORMATS_CHARACTER_API_VERSION);
        req.data = data.data();
        req.data_size = data.size();
        req.out_vram_rects = out.vram_rects.data();
        req.vram_rect_capacity = out.vram_rects.size();
        req.out_cluts = out.cluts.data();
        req.clut_capacity = out.cluts.size();
        req.out_anims = out.anims.data();
        req.anim_capacity = out.anims.size();
        req.out_frames = out.frames.data();
        req.frame_capacity = out.frames.size();
        formats_character_decode_result_t res{};
        const abi_status_t status = m_api->decode_bundle(&req, &res);
        if (status != ABI_STATUS_OK)
        {
            return fail(status, "character decode_bundle failed", __FILE__, __LINE__);
        }
        out.desc = res.desc;
        out.vram_rects.resize(res.vram_rects_written);
        out.cluts.resize(res.cluts_written);
        out.anims.resize(res.anims_written);
        out.frames.resize(res.frames_written);
        return out;
    }

    [[nodiscard]] sdk::Result<AnimLookup> lookup_anim(std::span<const std::uint8_t> data,
                                                      std::uint32_t anim_id) const
    {
        if (!valid())
        {
            return fail(ABI_STATUS_INVALID_STATE, "character API table is incompatible", __FILE__,
                        __LINE__);
        }
        formats_character_lookup_request_t req{};
        req.header =
            sdk::header_for<formats_character_lookup_request_t>(FORMATS_CHARACTER_API_VERSION);
        req.data = data.data();
        req.data_size = data.size();
        req.target_id = anim_id;
        formats_character_anim_result_t res{};
        const abi_status_t status = m_api->lookup_anim(&req, &res);
        if (status != ABI_STATUS_OK)
        {
            return fail(status, "character lookup_anim failed", __FILE__, __LINE__);
        }
        return AnimLookup{res.array_index, res.anim};
    }

    [[nodiscard]] sdk::Result<FrameLookup> lookup_frame(std::span<const std::uint8_t> data,
                                                        std::uint32_t frame_id) const
    {
        if (!valid())
        {
            return fail(ABI_STATUS_INVALID_STATE, "character API table is incompatible", __FILE__,
                        __LINE__);
        }
        formats_character_lookup_request_t req{};
        req.header =
            sdk::header_for<formats_character_lookup_request_t>(FORMATS_CHARACTER_API_VERSION);
        req.data = data.data();
        req.data_size = data.size();
        req.target_id = frame_id;
        formats_character_frame_result_t res{};
        const abi_status_t status = m_api->lookup_frame(&req, &res);
        if (status != ABI_STATUS_OK)
        {
            return fail(status, "character lookup_frame failed", __FILE__, __LINE__);
        }
        return FrameLookup{res.array_index, res.frame};
    }

    [[nodiscard]] sdk::Result<formats_character_vram_coords_t>
    compute_vram_coords(const formats_character_vram_query_t& query) const
    {
        if (!valid())
        {
            return fail(ABI_STATUS_INVALID_STATE, "character API table is incompatible", __FILE__,
                        __LINE__);
        }
        formats_character_vram_query_t req = query;
        req.header = sdk::header_for<formats_character_vram_query_t>(FORMATS_CHARACTER_API_VERSION);
        formats_character_vram_coords_t res{};
        const abi_status_t status = m_api->compute_vram_coords(&req, &res);
        if (status != ABI_STATUS_OK)
        {
            return fail(status, "character compute_vram_coords failed", __FILE__, __LINE__);
        }
        return res;
    }

    [[nodiscard]] sdk::Result<formats_character_window_rect_t>
    compute_window_rect(const formats_character_window_query_t& query) const
    {
        if (!valid())
        {
            return fail(ABI_STATUS_INVALID_STATE, "character API table is incompatible", __FILE__,
                        __LINE__);
        }
        formats_character_window_query_t req = query;
        req.header =
            sdk::header_for<formats_character_window_query_t>(FORMATS_CHARACTER_API_VERSION);
        formats_character_window_rect_t res{};
        const abi_status_t status = m_api->compute_window_rect(&req, &res);
        if (status != ABI_STATUS_OK)
        {
            return fail(status, "character compute_window_rect failed", __FILE__, __LINE__);
        }
        return res;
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

    const formats_character_api_t* m_api;
    const abi_diagnostic_sink_t* m_diagnostics;
};
} // namespace formats::character
