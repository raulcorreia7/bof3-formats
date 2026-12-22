#include "area_internal.hpp"

#include <array>

namespace formats::area::internal
{
namespace
{
constexpr std::size_t kBundleWidthOffset = 0x00U;
constexpr std::size_t kBundleHeightOffset = 0x01U;
constexpr std::size_t kBundleGridOff4Offset = 0x02U;
constexpr std::size_t kBundleCodeOff4Offset = 0x14U;
constexpr std::size_t kBundleColour0Offset = 0x1AU;
constexpr std::size_t kBundleColour1Offset = 0x1CU;
constexpr std::size_t kBundleScrollSeatOffset = 0x1EU;
constexpr std::size_t kBundleListAOff4Offset = 0x20U;
constexpr std::size_t kBundleListBOff4Offset = 0x22U;
constexpr std::size_t kBundleCellOff4Offset = 0x24U;
constexpr std::size_t kBundleObjectOff4Offset = 0x28U;
constexpr std::size_t kBundleHeightOff4Offset = 0x2AU;
constexpr std::array<std::size_t, FORMATS_AREA_BUNDLE_SELECTORS> kRectOff4Offsets = {
    0x04U, 0x08U, 0x0CU, 0x10U};
constexpr std::array<std::size_t, FORMATS_AREA_BUNDLE_SELECTORS> kQuadOff4Offsets = {
    0x06U, 0x0AU, 0x0EU, 0x12U};
constexpr std::size_t kMinCellWords = 2U;

bool count_list_records(const std::uint8_t* bytes, std::size_t start, std::size_t end,
                        std::uint32_t* out_count) noexcept
{
    std::uint32_t count = 0U;
    std::size_t at = start;
    while (at + kWordBytes <= end)
    {
        const std::uint32_t word = read_le32(bytes + at);
        if (word == 0U)
        {
            if (at + kWordBytes != end)
            {
                return false;
            }
            *out_count = count;
            return true;
        }
        const std::size_t record_words = (word >> kByteShift16) & kByteMask;
        if (record_words == 0U || at + (record_words * kWordBytes) > end)
        {
            return false;
        }
        ++count;
        at += record_words * kWordBytes;
    }
    return false;
}

bool count_objects(const std::uint8_t* bytes, std::size_t start, std::size_t end,
                   std::uint32_t* out_count) noexcept
{
    std::uint32_t count = 0U;
    std::size_t at = start;
    while (at + kWordBytes <= end)
    {
        const std::uint32_t word = read_le32(bytes + at);
        if (word == 0U)
        {
            if (at + kWordBytes != end)
            {
                return false;
            }
            *out_count = count;
            return true;
        }
        const std::size_t body_words = read_le16(bytes + at + 2U);
        if (at + kWordBytes + (body_words * kWordBytes) > end)
        {
            return false;
        }
        ++count;
        at += kWordBytes + (body_words * kWordBytes);
    }
    return false;
}

bool count_cells_24(const std::uint8_t* bytes, std::size_t start, std::size_t end,
                    std::uint32_t* out_count) noexcept
{
    std::uint32_t count = 0U;
    std::size_t at = start;
    while (at + kWordBytes <= end)
    {
        const std::uint32_t word = read_le32(bytes + at);
        if (word == 0U)
        {
            if (at + kWordBytes != end)
            {
                return false;
            }
            *out_count = count;
            return true;
        }
        const std::size_t cell_words = read_le16(bytes + at + 2U);
        if (cell_words < kMinCellWords || at + (cell_words * kWordBytes) > end)
        {
            return false;
        }
        const std::size_t body_end = at + (cell_words * kWordBytes);
        std::size_t cursor = at + kWordBytes;
        while (cursor < body_end)
        {
            const std::uint32_t rec = read_le32(bytes + cursor);
            const std::size_t rec_words = (rec >> kByteShift16) & kByteMask;
            if (rec_words == 0U || cursor + (rec_words * kWordBytes) > body_end)
            {
                return false;
            }
            cursor += rec_words * kWordBytes;
        }
        ++count;
        at = body_end;
    }
    return false;
}
} // namespace

abi_status_t inspect_bundle_bytes(const std::uint8_t* data, std::size_t data_size,
                                  formats_area_bundle_info_t* out_info) noexcept
{
    if (data == nullptr || data_size < FORMATS_AREA_BUNDLE_HEADER_BYTES)
    {
        return ABI_STATUS_CORRUPT_DATA;
    }
    const std::uint8_t width = data[kBundleWidthOffset];
    const std::uint8_t height = data[kBundleHeightOffset];
    const std::size_t cells = static_cast<std::size_t>(width) * static_cast<std::size_t>(height);
    const std::size_t codes = FORMATS_AREA_BUNDLE_HEADER_BYTES + (cells * FORMATS_AREA_BUNDLE_CELL_BYTES);
    if (read_le16(data + kBundleCodeOff4Offset) != (FORMATS_AREA_BUNDLE_BASE_WORDS + cells))
    {
        return ABI_STATUS_CORRUPT_DATA;
    }
    const std::size_t grid = static_cast<std::size_t>(read_le16(data + kBundleGridOff4Offset)) * kWordBytes;
    if (grid != codes + align4(cells))
    {
        return ABI_STATUS_CORRUPT_DATA;
    }
    const std::size_t grid_end = align4(grid + (cells * FORMATS_AREA_BUNDLE_GRID_BYTES));
    if (grid_end > data_size)
    {
        return ABI_STATUS_CORRUPT_DATA;
    }

    std::array<std::size_t, FORMATS_AREA_BUNDLE_SELECTORS> rects{};
    std::array<std::size_t, FORMATS_AREA_BUNDLE_SELECTORS> quads{};
    for (std::size_t i = 0U; i < FORMATS_AREA_BUNDLE_SELECTORS; ++i)
    {
        rects[i] = static_cast<std::size_t>(read_le16(data + kRectOff4Offsets[i])) * kWordBytes;
        quads[i] = static_cast<std::size_t>(read_le16(data + kQuadOff4Offsets[i])) * kWordBytes;
    }
    const std::size_t list_a = static_cast<std::size_t>(read_le16(data + kBundleListAOff4Offset)) * kWordBytes;
    const std::size_t list_b = static_cast<std::size_t>(read_le16(data + kBundleListBOff4Offset)) * kWordBytes;
    const std::size_t cells_24 = static_cast<std::size_t>(read_le16(data + kBundleCellOff4Offset)) * kWordBytes;
    const std::size_t objects = static_cast<std::size_t>(read_le16(data + kBundleObjectOff4Offset)) * kWordBytes;
    const std::size_t end = static_cast<std::size_t>(read_le16(data + kBundleHeightOff4Offset)) * kWordBytes;

    const std::array<std::size_t, (2U * FORMATS_AREA_BUNDLE_SELECTORS) + 6U> ordered = {
        grid_end, rects[0], quads[0], rects[1], quads[1], rects[2], quads[2],
        rects[3], quads[3], list_a,   list_b,   objects,  cells_24, end};
    for (std::size_t i = 1U; i < ordered.size(); ++i)
    {
        if (ordered[i - 1U] > ordered[i])
        {
            return ABI_STATUS_CORRUPT_DATA;
        }
    }
    if (end > data_size)
    {
        return ABI_STATUS_CORRUPT_DATA;
    }
    if (end < data_size && (data_size - end) != cells)
    {
        return ABI_STATUS_CORRUPT_DATA;
    }

    formats_area_bundle_info_t info{};
    stamp_header(&info.header, sizeof(info));
    info.width = width;
    info.height = height;
    info.colour[0] = read_le16(data + kBundleColour0Offset);
    info.colour[1] = read_le16(data + kBundleColour1Offset);
    info.scroll_seat = read_le16(data + kBundleScrollSeatOffset);
    info.tile_record_count =
        static_cast<std::uint32_t>((rects[0] - grid_end) / FORMATS_AREA_BUNDLE_TILE_BYTES);
    info.has_heights = (end < data_size) ? 1U : 0U;

    for (std::size_t i = 0U; i < FORMATS_AREA_BUNDLE_SELECTORS; ++i)
    {
        const std::size_t rect_bytes = quads[i] - rects[i];
        const std::size_t quad_stop = (i + 1U < FORMATS_AREA_BUNDLE_SELECTORS) ? rects[i + 1U] : list_a;
        const std::size_t quad_bytes = quad_stop - quads[i];
        if ((rect_bytes % FORMATS_AREA_BUNDLE_RECT_BYTES) != 0U ||
            (quad_bytes % FORMATS_AREA_BUNDLE_QUAD_BYTES) != 0U)
        {
            return ABI_STATUS_CORRUPT_DATA;
        }
        info.rect_counts[i] = static_cast<std::uint32_t>(rect_bytes / FORMATS_AREA_BUNDLE_RECT_BYTES);
        info.quad_counts[i] = static_cast<std::uint32_t>(quad_bytes / FORMATS_AREA_BUNDLE_QUAD_BYTES);
    }

    if (!count_list_records(data, list_a, list_b, &info.list_a_count) ||
        !count_list_records(data, list_b, objects, &info.list_b_count) ||
        !count_objects(data, objects, cells_24, &info.object_count) ||
        !count_cells_24(data, cells_24, end, &info.cell_24_count))
    {
        return ABI_STATUS_CORRUPT_DATA;
    }

    if (out_info != nullptr)
    {
        *out_info = info;
    }
    return ABI_STATUS_OK;
}
} // namespace formats::area::internal
