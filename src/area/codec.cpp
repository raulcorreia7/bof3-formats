#include "area_internal.hpp"

#include <cstring>
#include <limits>

namespace formats::area::internal
{
namespace
{
bool mul_overflow(std::size_t a, std::size_t b, std::size_t* out) noexcept
{
    if (b != 0U && a > (std::numeric_limits<std::size_t>::max() / b))
    {
        return true;
    }
    *out = a * b;
    return false;
}

bool add_overflow(std::size_t a, std::size_t b, std::size_t* out) noexcept
{
    if (a > (std::numeric_limits<std::size_t>::max() - b))
    {
        return true;
    }
    *out = a + b;
    return false;
}
} // namespace

bool compute_area_layout(std::size_t cell_count, std::size_t exit_count,
                         std::size_t* cells_offset, std::size_t* exits_offset,
                         std::size_t* total_bytes) noexcept
{
    std::size_t cells_bytes = 0U;
    std::size_t exits_bytes = 0U;
    std::size_t exits_off = 0U;
    std::size_t total = 0U;
    if (mul_overflow(cell_count, FORMATS_AREA_CELL_RECORD_BYTES, &cells_bytes) ||
        mul_overflow(exit_count, FORMATS_AREA_EXIT_RECORD_BYTES, &exits_bytes) ||
        add_overflow(FORMATS_AREA_HEADER_BYTES, cells_bytes, &exits_off) ||
        add_overflow(exits_off, exits_bytes, &total))
    {
        return false;
    }
    if (cells_offset != nullptr)
    {
        *cells_offset = FORMATS_AREA_HEADER_BYTES;
    }
    if (exits_offset != nullptr)
    {
        *exits_offset = exits_off;
    }
    if (total_bytes != nullptr)
    {
        *total_bytes = total;
    }
    return true;
}

void write_area_header(std::uint8_t* dst, const formats_area_desc_t& desc,
                       std::uint16_t exit_count) noexcept
{
    std::memset(dst, 0, FORMATS_AREA_HEADER_BYTES);
    write_le32(dst + 0U, FORMATS_AREA_MAGIC);
    write_le16(dst + 4U, FORMATS_AREA_FORMAT_VERSION);
    write_le16(dst + 6U, desc.width);
    write_le16(dst + 8U, desc.height);
    write_le16(dst + 10U, desc.cell_size);
    write_le16(dst + 12U, desc.scroll_seat);
    write_le16(dst + 14U, desc.colour[0]);
    write_le16(dst + 16U, desc.colour[1]);
    write_le_i16(dst + 18U, desc.camera_fov_deg_x100);
    write_le_i16(dst + 20U, desc.camera_pitch_deg_x100);
    write_le_i16(dst + 22U, desc.camera_yaw_deg_x100);
    write_le16(dst + 24U, desc.camera_distance);
    dst[26U] = desc.ambient_rgb[0];
    dst[27U] = desc.ambient_rgb[1];
    dst[28U] = desc.ambient_rgb[2];
    dst[29U] = desc.sun_rgb[0];
    dst[30U] = desc.sun_rgb[1];
    dst[31U] = desc.sun_rgb[2];
    write_le_i16(dst + 32U, desc.sun_dir_x1000[0]);
    write_le_i16(dst + 34U, desc.sun_dir_x1000[1]);
    write_le_i16(dst + 36U, desc.sun_dir_x1000[2]);
    write_le16(dst + 38U, exit_count);
}

abi_status_t parse_area_header(const std::uint8_t* data, std::size_t data_size,
                               formats_area_desc_t* out_desc, std::size_t* cells_offset,
                               std::size_t* exits_offset) noexcept
{
    if (data == nullptr || data_size < FORMATS_AREA_HEADER_BYTES)
    {
        return ABI_STATUS_CORRUPT_DATA;
    }
    if (read_le32(data + 0U) != FORMATS_AREA_MAGIC)
    {
        return ABI_STATUS_CORRUPT_DATA;
    }
    if (read_le16(data + 4U) != FORMATS_AREA_FORMAT_VERSION)
    {
        return ABI_STATUS_UNSUPPORTED;
    }
    formats_area_desc_t desc{};
    stamp_header(&desc.header, sizeof(desc));
    desc.width = read_le16(data + 6U);
    desc.height = read_le16(data + 8U);
    desc.cell_size = read_le16(data + 10U);
    desc.scroll_seat = read_le16(data + 12U);
    desc.colour[0] = read_le16(data + 14U);
    desc.colour[1] = read_le16(data + 16U);
    desc.camera_fov_deg_x100 = read_le_i16(data + 18U);
    desc.camera_pitch_deg_x100 = read_le_i16(data + 20U);
    desc.camera_yaw_deg_x100 = read_le_i16(data + 22U);
    desc.camera_distance = read_le16(data + 24U);
    desc.ambient_rgb[0] = data[26U];
    desc.ambient_rgb[1] = data[27U];
    desc.ambient_rgb[2] = data[28U];
    desc.sun_rgb[0] = data[29U];
    desc.sun_rgb[1] = data[30U];
    desc.sun_rgb[2] = data[31U];
    desc.sun_dir_x1000[0] = read_le_i16(data + 32U);
    desc.sun_dir_x1000[1] = read_le_i16(data + 34U);
    desc.sun_dir_x1000[2] = read_le_i16(data + 36U);
    desc.exit_count = read_le16(data + 38U);

    std::size_t cell_count = 0U;
    std::size_t total = 0U;
    if (mul_overflow(desc.width, desc.height, &cell_count) ||
        !compute_area_layout(cell_count, desc.exit_count, cells_offset, exits_offset, &total) ||
        total != data_size)
    {
        return ABI_STATUS_CORRUPT_DATA;
    }
    if (out_desc != nullptr)
    {
        *out_desc = desc;
    }
    return ABI_STATUS_OK;
}

void read_cell(const std::uint8_t* src, formats_area_cell_t* out) noexcept
{
    *out = formats_area_cell_t{};
    stamp_header(&out->header, sizeof(*out));
    for (std::size_t i = 0U; i < FORMATS_AREA_CELL_CORNERS; ++i)
    {
        out->corners[i] = static_cast<std::int8_t>(src[i]);
    }
    out->byte_code = src[4U];
    out->flags = src[5U];
    out->height_byte = src[6U];
    out->reserved = src[7U];
    out->tile_id = read_le16(src + 8U);
    out->pad = read_le16(src + 10U);
}

void write_cell(std::uint8_t* dst, const formats_area_cell_t& src) noexcept
{
    for (std::size_t i = 0U; i < FORMATS_AREA_CELL_CORNERS; ++i)
    {
        dst[i] = static_cast<std::uint8_t>(src.corners[i]);
    }
    dst[4U] = src.byte_code;
    dst[5U] = src.flags;
    dst[6U] = src.height_byte;
    dst[7U] = src.reserved;
    write_le16(dst + 8U, src.tile_id);
    write_le16(dst + 10U, src.pad);
}

void read_exit(const std::uint8_t* src, formats_area_exit_t* out) noexcept
{
    *out = formats_area_exit_t{};
    stamp_header(&out->header, sizeof(*out));
    out->exit_id = read_le32(src + 0U);
    out->x = read_le16(src + 4U);
    out->y = read_le16(src + 6U);
    out->w = read_le16(src + 8U);
    out->h = read_le16(src + 10U);
    out->target_area_id = read_le32(src + 12U);
    out->target_x = read_le16(src + 16U);
    out->target_y = read_le16(src + 18U);
    out->facing = read_le16(src + 20U);
    out->flags = read_le16(src + 22U);
}

void write_exit(std::uint8_t* dst, const formats_area_exit_t& src) noexcept
{
    write_le32(dst + 0U, src.exit_id);
    write_le16(dst + 4U, src.x);
    write_le16(dst + 6U, src.y);
    write_le16(dst + 8U, src.w);
    write_le16(dst + 10U, src.h);
    write_le32(dst + 12U, src.target_area_id);
    write_le16(dst + 16U, src.target_x);
    write_le16(dst + 18U, src.target_y);
    write_le16(dst + 20U, src.facing);
    write_le16(dst + 22U, src.flags);
}

bool validate_exit_bounds(const formats_area_exit_t& exit_item, std::uint16_t width,
                          std::uint16_t height) noexcept
{
    const std::uint32_t right = static_cast<std::uint32_t>(exit_item.x) + exit_item.w;
    const std::uint32_t bottom = static_cast<std::uint32_t>(exit_item.y) + exit_item.h;
    return right <= width && bottom <= height;
}

abi_status_t validate_area_contents(const std::uint8_t* data, std::size_t data_size,
                                    formats_area_desc_t* out_desc) noexcept
{
    formats_area_desc_t desc{};
    std::size_t cells_off = 0U;
    std::size_t exits_off = 0U;
    const abi_status_t status = parse_area_header(data, data_size, &desc, &cells_off, &exits_off);
    if (status != ABI_STATUS_OK)
    {
        return status;
    }
    const std::size_t cell_count =
        static_cast<std::size_t>(desc.width) * static_cast<std::size_t>(desc.height);
    for (std::size_t i = 0U; i < cell_count; ++i)
    {
        formats_area_cell_t cell{};
        read_cell(data + cells_off + (i * FORMATS_AREA_CELL_RECORD_BYTES), &cell);
        if ((cell.flags & ~kKnownCellFlags) != 0U)
        {
            return ABI_STATUS_CORRUPT_DATA;
        }
    }
    for (std::size_t i = 0U; i < desc.exit_count; ++i)
    {
        formats_area_exit_t exit_item{};
        read_exit(data + exits_off + (i * FORMATS_AREA_EXIT_RECORD_BYTES), &exit_item);
        if (!validate_exit_bounds(exit_item, desc.width, desc.height))
        {
            return ABI_STATUS_CORRUPT_DATA;
        }
    }
    if (out_desc != nullptr)
    {
        *out_desc = desc;
    }
    return ABI_STATUS_OK;
}
} // namespace formats::area::internal
