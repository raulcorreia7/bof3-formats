#pragma once

#include "formats/area/abi.h"
#include "sdk/abi.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>
#include <vector>

namespace formats::area
{
inline constexpr std::uint32_t kModuleId = 0x1006U;
inline constexpr std::uint32_t kMagic = FORMATS_AREA_MAGIC;
inline constexpr std::uint16_t kFormatVersion = FORMATS_AREA_FORMAT_VERSION;
inline constexpr std::size_t kHeaderBytes = FORMATS_AREA_HEADER_BYTES;
inline constexpr std::size_t kCellRecordBytes = FORMATS_AREA_CELL_RECORD_BYTES;
inline constexpr std::size_t kExitRecordBytes = FORMATS_AREA_EXIT_RECORD_BYTES;
inline constexpr std::size_t kBundleHeaderBytes = FORMATS_AREA_BUNDLE_HEADER_BYTES;

inline bool api_compatible(const formats_area_api_t* api) noexcept
{
    return api != nullptr &&
           sdk::header_compatible(api->header, FORMATS_AREA_API_VERSION,
                                  sizeof(formats_area_api_t)) &&
           api->validate_area != nullptr && api->encode_area != nullptr &&
           api->decode_area != nullptr && api->inspect_map_bundle != nullptr;
}

struct AreaDesc
{
    std::uint16_t width = 0U, height = 0U, cell_size = 0U, scroll_seat = 0U;
    std::array<std::uint16_t, 2> colour{};
    std::int16_t camera_fov_deg_x100 = 0, camera_pitch_deg_x100 = 0, camera_yaw_deg_x100 = 0;
    std::uint16_t camera_distance = 0U;
    std::array<std::uint8_t, 3> ambient_rgb{};
    std::array<std::uint8_t, 3> sun_rgb{};
    std::array<std::int16_t, 3> sun_dir_x1000{};
    std::uint16_t exit_count = 0U;
};

struct Cell
{
    std::array<std::int8_t, FORMATS_AREA_CELL_CORNERS> corners{};
    std::uint8_t byte_code = 0U, flags = 0U, height_byte = 0U;
    std::uint16_t tile_id = 0U;
};

struct Exit
{
    std::uint32_t exit_id = 0U;
    std::uint16_t x = 0U, y = 0U, w = 0U, h = 0U;
    std::uint32_t target_area_id = 0U;
    std::uint16_t target_x = 0U, target_y = 0U, facing = 0U, flags = 0U;
};

struct Area
{
    AreaDesc desc{};
    std::vector<Cell> cells;
    std::vector<Exit> exits;
};

struct BundleInfo
{
    std::uint8_t width = 0U, height = 0U;
    std::array<std::uint16_t, 2> colour{};
    std::uint16_t scroll_seat = 0U;
    std::uint32_t tile_record_count = 0U, list_a_count = 0U, list_b_count = 0U;
    std::uint32_t object_count = 0U, cell_24_count = 0U;
    bool has_heights = false;
    std::array<std::uint32_t, FORMATS_AREA_BUNDLE_SELECTORS> rect_counts{};
    std::array<std::uint32_t, FORMATS_AREA_BUNDLE_SELECTORS> quad_counts{};
};

class Codec
{
  public:
    explicit Codec(const formats_area_api_t* api,
                   const abi_diagnostic_sink_t* diagnostics = nullptr) noexcept
        : m_api(api), m_diagnostics(diagnostics)
    {
    }

    [[nodiscard]] bool valid() const noexcept { return api_compatible(m_api); }

    [[nodiscard]] sdk::Result<AreaDesc> validate_area(std::span<const std::uint8_t> data) const
    {
        if (!valid())
        {
            return fail(ABI_STATUS_INVALID_STATE, "area API table is incompatible", __FILE__, __LINE__);
        }
        formats_area_buffer_request_t req{
            sdk::header_for<formats_area_buffer_request_t>(FORMATS_AREA_API_VERSION),
            data.data(), data.size()};
        formats_area_desc_t out{};
        const abi_status_t status = m_api->validate_area(&req, &out);
        if (status != ABI_STATUS_OK)
        {
            return fail(status, "area validate_area failed", __FILE__, __LINE__);
        }
        return from_c_desc(out);
    }

    [[nodiscard]] sdk::Result<std::size_t> encode_area(const Area& area,
                                                       std::span<std::uint8_t> out_buffer) const
    {
        if (!valid())
        {
            return fail(ABI_STATUS_INVALID_STATE, "area API table is incompatible", __FILE__, __LINE__);
        }
        formats_area_desc_t desc = to_c_desc(area.desc);
        desc.exit_count = static_cast<std::uint16_t>(area.exits.size());
        std::vector<formats_area_cell_t> c_cells;
        c_cells.reserve(area.cells.size());
        for (const auto& c : area.cells)
        {
            c_cells.push_back({sdk::header_for<formats_area_cell_t>(FORMATS_AREA_API_VERSION),
                               {c.corners[0], c.corners[1], c.corners[2], c.corners[3]},
                               c.byte_code, c.flags, c.height_byte, 0U, c.tile_id, 0U});
        }
        std::vector<formats_area_exit_t> c_exits;
        c_exits.reserve(area.exits.size());
        for (const auto& e : area.exits)
        {
            c_exits.push_back({sdk::header_for<formats_area_exit_t>(FORMATS_AREA_API_VERSION),
                               e.exit_id, e.x, e.y, e.w, e.h, e.target_area_id,
                               e.target_x, e.target_y, e.facing, e.flags});
        }
        formats_area_encode_request_t req{
            sdk::header_for<formats_area_encode_request_t>(FORMATS_AREA_API_VERSION),
            &desc, c_cells.data(), c_cells.size(), c_exits.data(), c_exits.size(),
            out_buffer.data(), out_buffer.size()};
        formats_area_encode_result_t result{};
        const abi_status_t status = m_api->encode_area(&req, &result);
        if (status != ABI_STATUS_OK)
        {
            return fail(status, "area encode_area failed", __FILE__, __LINE__);
        }
        return result.bytes_written;
    }

    [[nodiscard]] sdk::Result<Area> decode_area(std::span<const std::uint8_t> data) const
    {
        auto desc = validate_area(data);
        if (!desc.has_value())
        {
            return std::unexpected(desc.error());
        }
        const std::size_t cell_count =
            static_cast<std::size_t>(desc->width) * static_cast<std::size_t>(desc->height);
        std::vector<formats_area_cell_t> c_cells(cell_count);
        std::vector<formats_area_exit_t> c_exits(desc->exit_count);
        formats_area_decode_request_t req{
            sdk::header_for<formats_area_decode_request_t>(FORMATS_AREA_API_VERSION),
            data.data(), data.size(), c_cells.data(), c_cells.size(),
            c_exits.data(), c_exits.size()};
        formats_area_decode_result_t result{};
        const abi_status_t status = m_api->decode_area(&req, &result);
        if (status != ABI_STATUS_OK)
        {
            return fail(status, "area decode_area failed", __FILE__, __LINE__);
        }
        Area out{};
        out.desc = from_c_desc(result.desc);
        out.cells.reserve(result.cells_written);
        for (std::size_t i = 0U; i < result.cells_written; ++i)
        {
            const auto& c = c_cells[i];
            out.cells.push_back({{c.corners[0], c.corners[1], c.corners[2], c.corners[3]},
                                 c.byte_code, c.flags, c.height_byte, c.tile_id});
        }
        out.exits.reserve(result.exits_written);
        for (std::size_t i = 0U; i < result.exits_written; ++i)
        {
            const auto& e = c_exits[i];
            out.exits.push_back({e.exit_id, e.x, e.y, e.w, e.h, e.target_area_id,
                                 e.target_x, e.target_y, e.facing, e.flags});
        }
        return out;
    }

    [[nodiscard]] sdk::Result<BundleInfo> inspect_map_bundle(std::span<const std::uint8_t> data) const
    {
        if (!valid())
        {
            return fail(ABI_STATUS_INVALID_STATE, "area API table is incompatible", __FILE__, __LINE__);
        }
        formats_area_buffer_request_t req{
            sdk::header_for<formats_area_buffer_request_t>(FORMATS_AREA_API_VERSION),
            data.data(), data.size()};
        formats_area_bundle_info_t info{};
        const abi_status_t status = m_api->inspect_map_bundle(&req, &info);
        if (status != ABI_STATUS_OK)
        {
            return fail(status, "area inspect_map_bundle failed", __FILE__, __LINE__);
        }
        BundleInfo out{info.width, info.height, {info.colour[0], info.colour[1]}, info.scroll_seat,
                       info.tile_record_count, info.list_a_count, info.list_b_count,
                       info.object_count, info.cell_24_count, info.has_heights != 0U, {}, {}};
        for (std::size_t i = 0U; i < FORMATS_AREA_BUNDLE_SELECTORS; ++i)
        {
            out.rect_counts[i] = info.rect_counts[i];
            out.quad_counts[i] = info.quad_counts[i];
        }
        return out;
    }

  private:
    static formats_area_desc_t to_c_desc(const AreaDesc& d) noexcept
    {
        return {sdk::header_for<formats_area_desc_t>(FORMATS_AREA_API_VERSION),
                d.width, d.height, d.cell_size, d.scroll_seat, {d.colour[0], d.colour[1]},
                d.camera_fov_deg_x100, d.camera_pitch_deg_x100, d.camera_yaw_deg_x100,
                d.camera_distance, {d.ambient_rgb[0], d.ambient_rgb[1], d.ambient_rgb[2]},
                {d.sun_rgb[0], d.sun_rgb[1], d.sun_rgb[2]},
                {d.sun_dir_x1000[0], d.sun_dir_x1000[1], d.sun_dir_x1000[2]}, d.exit_count};
    }

    static AreaDesc from_c_desc(const formats_area_desc_t& d) noexcept
    {
        return {d.width, d.height, d.cell_size, d.scroll_seat, {d.colour[0], d.colour[1]},
                d.camera_fov_deg_x100, d.camera_pitch_deg_x100, d.camera_yaw_deg_x100,
                d.camera_distance, {d.ambient_rgb[0], d.ambient_rgb[1], d.ambient_rgb[2]},
                {d.sun_rgb[0], d.sun_rgb[1], d.sun_rgb[2]},
                {d.sun_dir_x1000[0], d.sun_dir_x1000[1], d.sun_dir_x1000[2]}, d.exit_count};
    }

    [[nodiscard]] std::unexpected<sdk::Error> fail(abi_status_t status, std::string_view message,
                                                   const char* file,
                                                   std::uint32_t line) const noexcept
    {
        sdk::emit_diagnostic(m_diagnostics, ABI_SEVERITY_ERROR, status, kModuleId, message, 0, file,
                             line);
        return std::unexpected(sdk::Error{status, sdk::status_text(status)});
    }

    const formats_area_api_t* m_api;
    const abi_diagnostic_sink_t* m_diagnostics;
};
} // namespace formats::area
