#include "formats/tim/abi.h"
#include "formats/tim/facade.hpp"

#include <array>
#include <cassert>
#include <cstdint>
#include <cstdio>
#include <vector>

namespace
{
constexpr std::uint16_t kRgb555Red = 0x001FU;
constexpr std::uint16_t kRgb555Green = 0x03E0U;
constexpr std::uint16_t kRgb555Blue = 0x7C00U;
constexpr std::uint16_t kRgb555White = 0x7FFFU;
constexpr std::uint16_t kRgb555Zero = 0x0000U;
constexpr std::uint16_t kStpBit = 0x8000U;

void TestColorConversions()
{
    const formats::tim::Codec codec(formats_tim_api());
    assert(codec.valid());

    const std::array<std::uint16_t, 5> src = {kRgb555Zero, kRgb555Red, kRgb555Green, kRgb555Blue,
                                              kRgb555White};
    std::array<std::uint8_t, 20> rgba{};
    auto count = codec.rgb555_to_rgba8888(src, rgba, FORMATS_TIM_COLOR_EXPAND, true);
    assert(count.has_value() && *count == 5U);
    assert(rgba[3] == 0U);
    assert(rgba[4] == 255U && rgba[5] == 0U && rgba[6] == 0U && rgba[7] == 255U);
    assert(rgba[8] == 0U && rgba[9] == 255U && rgba[10] == 0U && rgba[11] == 255U);
    assert(rgba[12] == 0U && rgba[13] == 0U && rgba[14] == 255U && rgba[15] == 255U);
    assert(rgba[16] == 255U && rgba[17] == 255U && rgba[18] == 255U && rgba[19] == 255U);

    auto shifted = codec.rgb555_to_rgba8888(src, rgba, FORMATS_TIM_COLOR_SHIFT, false);
    assert(shifted.has_value() && *shifted == 5U);
    assert(rgba[3] == 255U && rgba[4] == 248U);

    rgba[7] = 180U;
    std::array<std::uint16_t, 5> round_trip{};
    auto back = codec.rgba8888_to_rgb555(rgba, round_trip, 128U, true);
    assert(back.has_value() && *back == 5U);
    assert((round_trip[1] & kStpBit) != 0U);
    assert((round_trip[1] & 0x7FFFU) == kRgb555Red);
    assert(round_trip[4] == kRgb555White);
}

void TestTim4BppAnd8BppAnd16BppAnd24Bpp()
{
    const formats::tim::Codec codec(formats_tim_api());

    // 4bpp: 4 pixels x 1 row = 1 word, 16-color CLUT.
    std::array<std::uint16_t, 16> clut4{};
    clut4[0] = kRgb555Zero;
    clut4[1] = kRgb555Red;
    clut4[2] = kRgb555Green;
    clut4[3] = kRgb555Blue;
    const std::array<std::uint8_t, 2> img4 = {0x10U, 0x32U};
    formats_tim_encode_request_t req4{};
    req4.mode = FORMATS_TIM_MODE_4BPP;
    req4.has_clut = 1U;
    req4.clut_x = 0U;
    req4.clut_y = 480U;
    req4.clut_word_width = 16U;
    req4.clut_height = 1U;
    req4.clut_data = reinterpret_cast<const std::uint8_t*>(clut4.data());
    req4.clut_size = clut4.size() * sizeof(std::uint16_t);
    req4.image_x = 320U;
    req4.image_y = 0U;
    req4.image_word_width = 1U;
    req4.image_height = 1U;
    req4.image_data = img4.data();
    req4.image_size = img4.size();

    std::vector<std::uint8_t> tim4(128U);
    auto n4 = codec.encode(req4, tim4);
    assert(n4.has_value());
    tim4.resize(*n4);
    auto info4 = codec.inspect(tim4);
    assert(info4.has_value() && info4->mode == FORMATS_TIM_MODE_4BPP && info4->has_clut);
    assert(info4->pixel_width == 4U && info4->pixel_height == 1U);
    std::array<std::uint8_t, 16> rgba4{};
    auto dec4 = codec.decode_rgba(tim4, rgba4, 0U, FORMATS_TIM_COLOR_EXPAND, true);
    assert(dec4.has_value() && dec4->bytes_written == 16U);
    assert(rgba4[3] == 0U && rgba4[4] == 255U && rgba4[9] == 255U && rgba4[14] == 255U);

    // 8bpp: 2 pixels x 1 row = 1 word, 256-color CLUT.
    std::array<std::uint16_t, 256> clut8{};
    clut8[5] = kRgb555White;
    const std::array<std::uint8_t, 2> img8 = {0U, 5U};
    formats_tim_encode_request_t req8 = req4;
    req8.mode = FORMATS_TIM_MODE_8BPP;
    req8.clut_word_width = 256U;
    req8.clut_data = reinterpret_cast<const std::uint8_t*>(clut8.data());
    req8.clut_size = clut8.size() * sizeof(std::uint16_t);
    req8.image_data = img8.data();
    req8.image_size = img8.size();
    std::vector<std::uint8_t> tim8(600U);
    auto n8 = codec.encode(req8, tim8);
    assert(n8.has_value());
    tim8.resize(*n8);
    std::array<std::uint8_t, 8> rgba8{};
    auto dec8 = codec.decode_rgba(tim8, rgba8, 0U, FORMATS_TIM_COLOR_EXPAND, true);
    assert(dec8.has_value() && rgba8[3] == 0U && rgba8[4] == 255U && rgba8[7] == 255U);

    // 16bpp direct color.
    const std::array<std::uint16_t, 2> img16 = {kRgb555Red, kRgb555Blue};
    formats_tim_encode_request_t req16{};
    req16.mode = FORMATS_TIM_MODE_16BPP;
    req16.image_word_width = 2U;
    req16.image_height = 1U;
    req16.image_data = reinterpret_cast<const std::uint8_t*>(img16.data());
    req16.image_size = img16.size() * sizeof(std::uint16_t);
    std::vector<std::uint8_t> tim16(64U);
    auto n16 = codec.encode(req16, tim16);
    assert(n16.has_value());
    tim16.resize(*n16);
    std::array<std::uint8_t, 8> rgba16{};
    auto dec16 = codec.decode_rgba(tim16, rgba16);
    assert(dec16.has_value() && rgba16[0] == 255U && rgba16[6] == 255U);

    // 24bpp direct color: 2 pixels = 6 bytes = 3 words.
    const std::array<std::uint8_t, 6> img24 = {10U, 20U, 30U, 40U, 50U, 60U};
    formats_tim_encode_request_t req24{};
    req24.mode = FORMATS_TIM_MODE_24BPP;
    req24.image_word_width = 3U;
    req24.image_height = 1U;
    req24.image_data = img24.data();
    req24.image_size = img24.size();
    std::vector<std::uint8_t> tim24(64U);
    auto n24 = codec.encode(req24, tim24);
    assert(n24.has_value());
    tim24.resize(*n24);
    auto info24 = codec.inspect(tim24);
    assert(info24.has_value() && info24->pixel_width == 2U && info24->pixel_height == 1U);
    std::array<std::uint8_t, 8> rgba24{};
    auto dec24 = codec.decode_rgba(tim24, rgba24);
    assert(dec24.has_value() && rgba24[0] == 10U && rgba24[4] == 40U && rgba24[7] == 255U);
}
} // namespace

int main()
{
    TestColorConversions();
    TestTim4BppAnd8BppAnd16BppAnd24Bpp();
    std::printf("FORMATS_TIM_TEST_OK\n");
    return 0;
}
