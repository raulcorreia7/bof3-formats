#pragma once

#include "formats/sprite/abi.h"
#include "sdk/abi.hpp"

#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>
#include <vector>

namespace formats::sprite
{
inline constexpr std::uint32_t kModuleId = 0x1005U;
inline constexpr std::uint32_t kMagic = FORMATS_SPRITE_MAGIC;
inline constexpr std::uint16_t kFormatVersion = FORMATS_SPRITE_FORMAT_VERSION;
inline constexpr std::size_t kHeaderBytes = FORMATS_SPRITE_HEADER_BYTES;
inline constexpr std::size_t kFrameRecordBytes = FORMATS_SPRITE_FRAME_RECORD_BYTES;
inline constexpr std::size_t kClipRecordBytes = FORMATS_SPRITE_CLIP_RECORD_BYTES;
inline constexpr std::size_t kClipFrameRecordBytes = FORMATS_SPRITE_CLIP_FRAME_RECORD_BYTES;

inline bool api_compatible(const formats_sprite_api_t* api) noexcept
{
    return api != nullptr &&
           sdk::header_compatible(api->header, FORMATS_SPRITE_API_VERSION,
                                  sizeof(formats_sprite_api_t)) &&
           api->validate_sheet != nullptr && api->encode_sheet != nullptr &&
           api->decode_sheet != nullptr && api->find_frame != nullptr &&
           api->get_frame_at != nullptr && api->find_clip != nullptr;
}

struct SheetDesc
{
    std::uint16_t sheet_width = 0U;
    std::uint16_t sheet_height = 0U;
    std::uint16_t frame_count = 0U;
    std::uint16_t clip_count = 0U;
    std::uint32_t clip_frame_count = 0U;
    std::uint16_t flags = 0U;
};

struct Frame
{
    std::uint32_t frame_id = 0U;
    std::uint16_t x = 0U, y = 0U, w = 0U, h = 0U;
    std::int16_t pivot_x = 0, pivot_y = 0;
    std::uint16_t palette_index = 0U, flags = 0U;
};

struct Clip
{
    std::uint32_t clip_id = 0U;
    std::uint32_t first_frame_index = 0U;
    std::uint16_t frame_ref_count = 0U;
    std::uint16_t flags = 0U;
};

struct ClipFrame
{
    std::uint32_t frame_array_index = 0U;
    std::uint16_t duration_ticks = 0U;
};

struct Sheet
{
    SheetDesc desc{};
    std::vector<Frame> frames;
    std::vector<Clip> clips;
    std::vector<ClipFrame> clip_frames;
};

struct FrameLookup
{
    std::uint32_t array_index = 0U;
    Frame frame{};
};

struct ClipLookup
{
    std::uint32_t array_index = 0U;
    Clip clip{};
};

class Codec
{
  public:
    explicit Codec(const formats_sprite_api_t* api,
                   const abi_diagnostic_sink_t* diagnostics = nullptr) noexcept
        : m_api(api), m_diagnostics(diagnostics)
    {
    }

    [[nodiscard]] bool valid() const noexcept { return api_compatible(m_api); }

    [[nodiscard]] sdk::Result<SheetDesc> validate_sheet(std::span<const std::uint8_t> data) const
    {
        if (!valid())
        {
            return fail(ABI_STATUS_INVALID_STATE, "sprite API table is incompatible", __FILE__, __LINE__);
        }
        formats_sprite_buffer_request_t req{
            sdk::header_for<formats_sprite_buffer_request_t>(FORMATS_SPRITE_API_VERSION),
            data.data(), data.size()};
        formats_sprite_sheet_desc_t out{};
        const abi_status_t status = m_api->validate_sheet(&req, &out);
        if (status != ABI_STATUS_OK)
        {
            return fail(status, "sprite validate_sheet failed", __FILE__, __LINE__);
        }
        if (!sdk::header_compatible(out.header, FORMATS_SPRITE_API_VERSION, sizeof(out)))
        {
            return fail(ABI_STATUS_INVALID_STATE, "sprite desc header incompatible", __FILE__, __LINE__);
        }
        return from_c_desc(out);
    }

    [[nodiscard]] sdk::Result<std::size_t> encode_sheet(const Sheet& sheet,
                                                        std::span<std::uint8_t> out_buffer) const
    {
        if (!valid())
        {
            return fail(ABI_STATUS_INVALID_STATE, "sprite API table is incompatible", __FILE__, __LINE__);
        }
        formats_sprite_sheet_desc_t desc{
            sdk::header_for<formats_sprite_sheet_desc_t>(FORMATS_SPRITE_API_VERSION),
            sheet.desc.sheet_width, sheet.desc.sheet_height,
            static_cast<std::uint16_t>(sheet.frames.size()),
            static_cast<std::uint16_t>(sheet.clips.size()),
            static_cast<std::uint32_t>(sheet.clip_frames.size()),
            sheet.desc.flags, 0U};

        std::vector<formats_sprite_frame_t> c_frames;
        c_frames.reserve(sheet.frames.size());
        for (const auto& f : sheet.frames)
        {
            c_frames.push_back({sdk::header_for<formats_sprite_frame_t>(FORMATS_SPRITE_API_VERSION),
                                f.frame_id, f.x, f.y, f.w, f.h, f.pivot_x, f.pivot_y,
                                f.palette_index, f.flags});
        }
        std::vector<formats_sprite_clip_t> c_clips;
        c_clips.reserve(sheet.clips.size());
        for (const auto& c : sheet.clips)
        {
            c_clips.push_back({sdk::header_for<formats_sprite_clip_t>(FORMATS_SPRITE_API_VERSION),
                               c.clip_id, c.first_frame_index, c.frame_ref_count, c.flags});
        }
        std::vector<formats_sprite_clip_frame_t> c_clip_frames;
        c_clip_frames.reserve(sheet.clip_frames.size());
        for (const auto& cf : sheet.clip_frames)
        {
            c_clip_frames.push_back(
                {sdk::header_for<formats_sprite_clip_frame_t>(FORMATS_SPRITE_API_VERSION),
                 cf.frame_array_index, cf.duration_ticks, 0U});
        }
        formats_sprite_encode_request_t req{
            sdk::header_for<formats_sprite_encode_request_t>(FORMATS_SPRITE_API_VERSION),
            &desc, c_frames.data(), c_frames.size(), c_clips.data(), c_clips.size(),
            c_clip_frames.data(), c_clip_frames.size(), out_buffer.data(), out_buffer.size()};
        formats_sprite_encode_result_t result{};
        const abi_status_t status = m_api->encode_sheet(&req, &result);
        if (status != ABI_STATUS_OK)
        {
            return fail(status, "sprite encode_sheet failed", __FILE__, __LINE__);
        }
        return result.bytes_written;
    }

    [[nodiscard]] sdk::Result<Sheet> decode_sheet(std::span<const std::uint8_t> data) const
    {
        auto desc = validate_sheet(data);
        if (!desc.has_value())
        {
            return std::unexpected(desc.error());
        }
        std::vector<formats_sprite_frame_t> c_frames(desc->frame_count);
        std::vector<formats_sprite_clip_t> c_clips(desc->clip_count);
        std::vector<formats_sprite_clip_frame_t> c_clip_frames(desc->clip_frame_count);
        formats_sprite_decode_request_t req{
            sdk::header_for<formats_sprite_decode_request_t>(FORMATS_SPRITE_API_VERSION),
            data.data(), data.size(), c_frames.data(), c_frames.size(), c_clips.data(),
            c_clips.size(), c_clip_frames.data(), c_clip_frames.size()};
        formats_sprite_decode_result_t result{};
        const abi_status_t status = m_api->decode_sheet(&req, &result);
        if (status != ABI_STATUS_OK)
        {
            return fail(status, "sprite decode_sheet failed", __FILE__, __LINE__);
        }
        Sheet out{};
        out.desc = from_c_desc(result.desc);
        out.frames.reserve(result.frames_written);
        for (std::size_t i = 0U; i < result.frames_written; ++i)
        {
            out.frames.push_back(from_c_frame(c_frames[i]));
        }
        out.clips.reserve(result.clips_written);
        for (std::size_t i = 0U; i < result.clips_written; ++i)
        {
            const auto& c = c_clips[i];
            out.clips.push_back({c.clip_id, c.first_frame_index, c.frame_ref_count, c.flags});
        }
        out.clip_frames.reserve(result.clip_frames_written);
        for (std::size_t i = 0U; i < result.clip_frames_written; ++i)
        {
            out.clip_frames.push_back(
                {c_clip_frames[i].frame_array_index, c_clip_frames[i].duration_ticks});
        }
        return out;
    }

    [[nodiscard]] sdk::Result<FrameLookup> find_frame(std::span<const std::uint8_t> data,
                                                      std::uint32_t frame_id) const
    {
        if (!valid())
        {
            return fail(ABI_STATUS_INVALID_STATE, "sprite API table is incompatible", __FILE__, __LINE__);
        }
        formats_sprite_find_frame_request_t req{
            sdk::header_for<formats_sprite_find_frame_request_t>(FORMATS_SPRITE_API_VERSION),
            data.data(), data.size(), frame_id};
        formats_sprite_frame_result_t result{};
        const abi_status_t status = m_api->find_frame(&req, &result);
        if (status != ABI_STATUS_OK)
        {
            return fail(status, "sprite find_frame failed", __FILE__, __LINE__);
        }
        return FrameLookup{result.array_index, from_c_frame(result.frame)};
    }

    [[nodiscard]] sdk::Result<ClipLookup> find_clip(std::span<const std::uint8_t> data,
                                                    std::uint32_t clip_id) const
    {
        if (!valid())
        {
            return fail(ABI_STATUS_INVALID_STATE, "sprite API table is incompatible", __FILE__, __LINE__);
        }
        formats_sprite_find_clip_request_t req{
            sdk::header_for<formats_sprite_find_clip_request_t>(FORMATS_SPRITE_API_VERSION),
            data.data(), data.size(), clip_id};
        formats_sprite_clip_result_t result{};
        const abi_status_t status = m_api->find_clip(&req, &result);
        if (status != ABI_STATUS_OK)
        {
            return fail(status, "sprite find_clip failed", __FILE__, __LINE__);
        }
        const auto& c = result.clip;
        return ClipLookup{result.array_index,
                          Clip{c.clip_id, c.first_frame_index, c.frame_ref_count, c.flags}};
    }

  private:
    static SheetDesc from_c_desc(const formats_sprite_sheet_desc_t& d) noexcept
    {
        return {d.sheet_width, d.sheet_height, d.frame_count, d.clip_count,
                d.clip_frame_count, d.flags};
    }

    static Frame from_c_frame(const formats_sprite_frame_t& f) noexcept
    {
        return {f.frame_id, f.x, f.y, f.w, f.h, f.pivot_x, f.pivot_y, f.palette_index, f.flags};
    }

    [[nodiscard]] std::unexpected<sdk::Error> fail(abi_status_t status, std::string_view message,
                                                   const char* file,
                                                   std::uint32_t line) const noexcept
    {
        sdk::emit_diagnostic(m_diagnostics, ABI_SEVERITY_ERROR, status, kModuleId, message, 0, file,
                             line);
        return std::unexpected(sdk::Error{status, sdk::status_text(status)});
    }

    const formats_sprite_api_t* m_api;
    const abi_diagnostic_sink_t* m_diagnostics;
};
} // namespace formats::sprite
