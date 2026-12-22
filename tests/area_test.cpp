#include "formats/area/abi.h"
#include "formats/area/facade.hpp"

#include <cassert>
#include <cstdint>
#include <cstdio>
#include <vector>

namespace
{
void WriteLe16(std::vector<std::uint8_t>& buf, std::size_t offset, std::uint16_t v)
{
    buf[offset] = static_cast<std::uint8_t>(v & 0xFFU);
    buf[offset + 1U] = static_cast<std::uint8_t>((v >> 8U) & 0xFFU);
}

void WriteLe32(std::vector<std::uint8_t>& buf, std::uint32_t v)
{
    buf.push_back(static_cast<std::uint8_t>(v & 0xFFU));
    buf.push_back(static_cast<std::uint8_t>((v >> 8U) & 0xFFU));
    buf.push_back(static_cast<std::uint8_t>((v >> 16U) & 0xFFU));
    buf.push_back(static_cast<std::uint8_t>((v >> 24U) & 0xFFU));
}

void TestCAbi()
{
    static_assert(offsetof(formats_area_api_t, header) == 0);
    static_assert(offsetof(formats_area_desc_t, header) == 0);
    static_assert(offsetof(formats_area_cell_t, header) == 0);
    static_assert(offsetof(formats_area_exit_t, header) == 0);
    static_assert(offsetof(formats_area_bundle_info_t, header) == 0);
    assert(formats::area::api_compatible(formats_area_api()));
}

void TestStructuredAreaRoundTrip()
{
    const formats::area::Codec codec(formats_area_api());
    formats::area::Area area{};
    area.desc.width = 2U;
    area.desc.height = 2U;
    area.desc.cell_size = 128U;
    area.desc.scroll_seat = 7U;
    area.desc.colour = {0x7C00U, 0x03E0U};
    area.desc.camera_fov_deg_x100 = 4500;
    area.desc.camera_pitch_deg_x100 = -3500;
    area.desc.camera_yaw_deg_x100 = 1500;
    area.desc.camera_distance = 600U;
    area.desc.ambient_rgb = {40U, 48U, 64U};
    area.desc.sun_rgb = {255U, 240U, 220U};
    area.desc.sun_dir_x1000 = {500, -700, 500};
    area.cells = {
        {{-4, 0, 4, 8}, 1U, FORMATS_AREA_CELL_FLAG_WALKABLE, 10U, 3U},
        {{0, 0, 0, 0}, 2U, FORMATS_AREA_CELL_FLAG_WALKABLE | FORMATS_AREA_CELL_FLAG_TRIGGER, 12U, 4U},
        {{0, 0, 0, 0}, 0U, FORMATS_AREA_CELL_FLAG_WATER, 0U, 5U},
        {{2, 2, 2, 2}, 9U, FORMATS_AREA_CELL_FLAG_EXIT | FORMATS_AREA_CELL_FLAG_WALKABLE, 8U, 6U},
    };
    area.exits = {{42U, 1U, 1U, 1U, 1U, 100U, 4U, 5U, 2U, 0U}};

    const std::size_t expected =
        FORMATS_AREA_HEADER_BYTES + (4U * FORMATS_AREA_CELL_RECORD_BYTES) + FORMATS_AREA_EXIT_RECORD_BYTES;
    std::vector<std::uint8_t> buf(expected, 0U);
    auto written = codec.encode_area(area, buf);
    assert(written.has_value() && *written == expected);

    auto decoded = codec.decode_area(buf);
    assert(decoded.has_value());
    assert(decoded->desc.width == 2U && decoded->desc.height == 2U);
    assert(decoded->desc.camera_pitch_deg_x100 == -3500);
    assert(decoded->desc.sun_dir_x1000[1] == -700);
    assert(decoded->cells[0].corners[0] == -4);
    assert(decoded->cells[1].flags == (FORMATS_AREA_CELL_FLAG_WALKABLE | FORMATS_AREA_CELL_FLAG_TRIGGER));
    assert(decoded->exits.size() == 1U && decoded->exits[0].target_area_id == 100U);

    formats::area::Area bad = area;
    bad.exits[0].x = 2U;
    assert(codec.encode_area(bad, buf).error().status == ABI_STATUS_INVALID_ARGUMENT);
}

void TestMapBundleInspector()
{
    const formats::area::Codec codec(formats_area_api());
    constexpr std::uint8_t kW = 2U;
    constexpr std::uint8_t kH = 2U;
    constexpr std::size_t kCells = kW * kH;
    std::vector<std::uint8_t> bundle(FORMATS_AREA_BUNDLE_HEADER_BYTES, 0U);
    bundle[0] = kW;
    bundle[1] = kH;
    WriteLe16(bundle, 0x14U, 12U + kCells);
    WriteLe16(bundle, 0x02U, 12U + kCells + 1U);
    WriteLe16(bundle, 0x1AU, 0x1234U);
    WriteLe16(bundle, 0x1CU, 0x5678U);
    WriteLe16(bundle, 0x1EU, 9U);

    // Cell records + codes (aligned to 4) + grid (aligned to 4) + 1 tile record word.
    bundle.resize(FORMATS_AREA_BUNDLE_HEADER_BYTES + (kCells * 4U) + 4U + (kCells * 2U), 0U);
    const std::size_t tile_off4 = bundle.size() / 4U;
    WriteLe32(bundle, 0x11223344U);
    const std::size_t rect0_off4 = bundle.size() / 4U;
    WriteLe32(bundle, 0x08080000U);
    const std::size_t quad0_off4 = bundle.size() / 4U;
    WriteLe32(bundle, 0x00000000U);
    WriteLe32(bundle, 0x00000000U);
    const std::size_t after_sel_off4 = bundle.size() / 4U;

    WriteLe16(bundle, 0x04U, static_cast<std::uint16_t>(rect0_off4));
    WriteLe16(bundle, 0x06U, static_cast<std::uint16_t>(quad0_off4));
    for (std::size_t s = 1U; s < FORMATS_AREA_BUNDLE_SELECTORS; ++s)
    {
        WriteLe16(bundle, 0x04U + (s * 4U), static_cast<std::uint16_t>(after_sel_off4));
        WriteLe16(bundle, 0x06U + (s * 4U), static_cast<std::uint16_t>(after_sel_off4));
    }

    const std::size_t list_a_off4 = bundle.size() / 4U;
    WriteLe32(bundle, 0x01010000U);
    WriteLe32(bundle, 0U);
    const std::size_t list_b_off4 = bundle.size() / 4U;
    WriteLe32(bundle, 0U);
    const std::size_t obj_off4 = bundle.size() / 4U;
    WriteLe32(bundle, 0x00010002U);
    WriteLe32(bundle, 0xAAAAAAAAU);
    WriteLe32(bundle, 0U);
    const std::size_t cell24_off4 = bundle.size() / 4U;
    WriteLe32(bundle, 0U);
    const std::size_t end_off4 = bundle.size() / 4U;
    // Append trailing W*H height bytes.
    bundle.insert(bundle.end(), kCells, 5U);

    WriteLe16(bundle, 0x20U, static_cast<std::uint16_t>(list_a_off4));
    WriteLe16(bundle, 0x22U, static_cast<std::uint16_t>(list_b_off4));
    WriteLe16(bundle, 0x28U, static_cast<std::uint16_t>(obj_off4));
    WriteLe16(bundle, 0x24U, static_cast<std::uint16_t>(cell24_off4));
    WriteLe16(bundle, 0x2AU, static_cast<std::uint16_t>(end_off4));
    assert(tile_off4 + 1U == rect0_off4);

    auto info = codec.inspect_map_bundle(bundle);
    assert(info.has_value());
    assert(info->width == 2U && info->height == 2U);
    assert(info->colour[0] == 0x1234U && info->colour[1] == 0x5678U);
    assert(info->scroll_seat == 9U);
    assert(info->tile_record_count == 1U);
    assert(info->rect_counts[0] == 1U && info->quad_counts[0] == 1U);
    assert(info->list_a_count == 1U && info->list_b_count == 0U);
    assert(info->object_count == 1U && info->cell_24_count == 0U);
    assert(info->has_heights);

    // Extra trailing byte breaks the W*H rule.
    bundle.push_back(0U);
    assert(codec.inspect_map_bundle(bundle).error().status == ABI_STATUS_CORRUPT_DATA);
}
} // namespace

int main()
{
    TestCAbi();
    TestStructuredAreaRoundTrip();
    TestMapBundleInspector();
    std::printf("FORMATS_AREA_TEST_OK\n");
    return 0;
}
