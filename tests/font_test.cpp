#include "formats/font/abi.h"
#include "formats/font/facade.hpp"

#include <array>
#include <cassert>
#include <cstdint>
#include <cstdio>
#include <vector>

namespace
{
void TestCAbi()
{
    static_assert(offsetof(formats_font_api_t, header) == 0);
    static_assert(offsetof(formats_font_sheet_desc_t, header) == 0);
    static_assert(offsetof(formats_font_glyph_metric_t, header) == 0);
    static_assert(offsetof(formats_font_kerning_pair_t, header) == 0);
    assert(formats::font::api_compatible(formats_font_api()));
}

void TestCellFormulas()
{
    const formats::font::Codec codec(formats_font_api());
    auto c0 = codec.message_cell(0x30U);
    assert(c0.has_value() && c0->u == 0U && c0->v == 0x48U);
    auto c1 = codec.message_cell(0x4EU);
    assert(c1.has_value() && c1->u == (30U * 8U) && c1->v == 0x48U);
    auto c2 = codec.message_cell(0x4FU);
    assert(c2.has_value() && c2->u == 0U && c2->v == (0x48U + 12U));
    auto c3 = codec.message_cell(0x12U);
    assert(c3.has_value() && c3->u == 16U && c3->v == 72U);

    auto n0 = codec.number_cell(0U);
    assert(n0.has_value());
    assert(n0->u == static_cast<std::uint16_t>((0x5B % 21) * 12));
    assert(n0->v == static_cast<std::uint16_t>((0x5B / 21) * 12));
}

void TestUnpackModes()
{
    const formats::font::Codec codec(formats_font_api());

    // 4bpp low-nibble first: [0x21, 0xF0] -> [1, 2, 0, 15].
    const std::array<std::uint8_t, 2> src4 = {0x21U, 0xF0U};
    std::array<std::uint8_t, 4> dst4{};
    auto r4 = codec.unpack_glyph(4U, 1U, FORMATS_FONT_BPP_4, src4, dst4);
    assert(r4.has_value() && *r4 == 4U);
    assert(dst4[0] == 1U && dst4[1] == 2U && dst4[2] == 0U && dst4[3] == 15U);

    // 8bpp direct copy.
    const std::array<std::uint8_t, 3> src8 = {9U, 42U, 255U};
    std::array<std::uint8_t, 3> dst8{};
    auto r8 = codec.unpack_glyph(3U, 1U, FORMATS_FONT_BPP_8, src8, dst8);
    assert(r8.has_value() && *r8 == 3U && dst8 == src8);

    // 1bpp MSB-first: 0b10110001 -> [1, 0, 1, 1, 0, 0, 0, 1].
    const std::array<std::uint8_t, 1> src1 = {0xB1U};
    std::array<std::uint8_t, 8> dst1{};
    auto r1 = codec.unpack_glyph(8U, 1U, FORMATS_FONT_BPP_1, src1, dst1);
    assert(r1.has_value() && *r1 == 8U);
    assert(dst1[0] == 1U && dst1[1] == 0U && dst1[2] == 1U && dst1[3] == 1U && dst1[4] == 0U &&
           dst1[7] == 1U);

    assert(codec.unpack_glyph(8U, 1U, 3U, src1, dst1).error().status == ABI_STATUS_INVALID_ARGUMENT);
}

void TestSheetRoundTrip()
{
    const formats::font::Codec codec(formats_font_api());
    formats::font::Sheet sheet{};
    sheet.desc.bpp = FORMATS_FONT_BPP_4;
    sheet.desc.sheet_width = 8U;
    sheet.desc.sheet_height = 2U;
    sheet.desc.glyph_width = 4U;
    sheet.desc.glyph_height = 2U;
    sheet.metrics = {{'A', 0U, 0U, 4U, 2U, 0, 1, 5U}, {'V', 4U, 0U, 4U, 2U, 0, 1, 5U}};
    sheet.kerning = {{'A', 'V', -1}};
    sheet.pixels = {0x10U, 0x32U, 0x54U, 0x76U, 0x98U, 0xBAU, 0xDCU, 0xFEU};

    const std::size_t expected =
        FORMATS_FONT_HEADER_BYTES + (2U * FORMATS_FONT_METRIC_RECORD_BYTES) +
        FORMATS_FONT_KERNING_RECORD_BYTES + sheet.pixels.size();
    std::vector<std::uint8_t> buf(expected, 0U);
    auto written = codec.encode_sheet(sheet, buf);
    assert(written.has_value() && *written == expected);

    auto decoded = codec.decode_sheet(buf);
    assert(decoded.has_value());
    assert(decoded->desc.bpp == FORMATS_FONT_BPP_4);
    assert(decoded->metrics.size() == 2U && decoded->metrics[1].codepoint == 'V');
    assert(decoded->kerning.size() == 1U && decoded->kerning[0].offset_x == -1);
    assert(decoded->pixels == sheet.pixels);

    sheet.metrics[0].box_x = 6U;
    sheet.metrics[0].box_w = 4U;
    assert(codec.encode_sheet(sheet, buf).error().status == ABI_STATUS_INVALID_ARGUMENT);
}
} // namespace

int main()
{
    TestCAbi();
    TestCellFormulas();
    TestUnpackModes();
    TestSheetRoundTrip();
    std::printf("FORMATS_FONT_TEST_OK\n");
    return 0;
}
