#include "formats/character/abi.h"
#include "formats/character/facade.hpp"

#include <array>
#include <cassert>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <vector>

namespace
{
struct DiagState
{
    int reports = 0;
    abi_status_t status = ABI_STATUS_OK;
    std::uint32_t module = 0U;
};

void RecordDiag(void* userdata, const abi_diagnostic_record_t* record)
{
    auto* state = static_cast<DiagState*>(userdata);
    state->reports += 1;
    state->status = record->status;
    state->module = record->module_id;
}

void TestCAbi()
{
    static_assert(sizeof(abi_header_t) == 8);
    static_assert(offsetof(formats_character_api_t, header) == 0);
    static_assert(offsetof(formats_character_bundle_desc_t, header) == 0);
    static_assert(offsetof(formats_character_vram_rect_t, header) == 0);
    static_assert(offsetof(formats_character_clut_entry_t, header) == 0);
    static_assert(offsetof(formats_character_anim_entry_t, header) == 0);
    static_assert(offsetof(formats_character_frame_t, header) == 0);

    const formats_character_api_t* api = formats_character_api();
    assert(api != nullptr);
    assert(api->header.abi_version == FORMATS_CHARACTER_API_VERSION);
    assert(api->header.struct_size == sizeof(formats_character_api_t));
    assert(formats::character::api_compatible(api));

    formats_character_api_t bad = *api;
    bad.header.abi_version = ABI_MAKE_VERSION(2, 0, 0);
    assert(!formats::character::api_compatible(&bad));

    formats_character_buffer_request_t req{};
    formats_character_bundle_desc_t desc{};
    assert(api->validate_bundle(&req, &desc) == ABI_STATUS_INVALID_ARGUMENT);
}

void TestBundleRoundTripAndLookup()
{
    const formats::character::Codec codec(formats_character_api());

    formats::character::Bundle b{};
    b.desc.character_id = 12U;
    b.desc.section_count = FORMATS_CHARACTER_SECTION_COUNT;
    b.desc.flags = 0x05U;

    formats_character_vram_rect_t rect{};
    rect.rect_id = 100U;
    rect.x = 640U;
    rect.y = 256U;
    rect.width = 64U;
    rect.height = 128U;
    rect.bpp = 4U;
    rect.page_column = 10U;
    rect.page_row = 1U;
    b.vram_rects.push_back(rect);

    formats_character_clut_entry_t clut{};
    clut.clut_id = 200U;
    clut.x = 160U;
    clut.y = 480U;
    clut.color_count = FORMATS_CHARACTER_PALETTE_COLORS;
    clut.bank_index = 0U;
    b.cluts.push_back(clut);

    formats_character_frame_t f0{};
    f0.frame_id = 300U;
    f0.vram_rect_index = 0U;
    f0.clut_index = 0U;
    f0.u = 0U;
    f0.v = 0U;
    f0.width = 32U;
    f0.height = 48U;
    f0.origin_x = -16;
    f0.origin_y = -48;
    b.frames.push_back(f0);

    formats_character_frame_t f1 = f0;
    f1.frame_id = 301U;
    f1.u = 32U;
    b.frames.push_back(f1);

    formats_character_anim_entry_t a0{};
    a0.anim_id = 400U;
    a0.first_frame_index = 0U;
    a0.frame_count = 2U;
    a0.ticks_per_frame = 4U;
    b.anims.push_back(a0);

    const std::size_t expected_size = FORMATS_CHARACTER_HEADER_BYTES +
                                      FORMATS_CHARACTER_VRAM_RECT_BYTES +
                                      FORMATS_CHARACTER_CLUT_ENTRY_BYTES +
                                      FORMATS_CHARACTER_ANIM_ENTRY_BYTES +
                                      (2U * FORMATS_CHARACTER_FRAME_BYTES);
    std::vector<std::uint8_t> buf(expected_size, 0U);
    auto written = codec.encode_bundle(b, buf);
    assert(written.has_value() && *written == expected_size);

    auto decoded = codec.decode_bundle(buf);
    assert(decoded.has_value());
    assert(decoded->desc.character_id == 12U);
    assert(decoded->desc.section_count == FORMATS_CHARACTER_SECTION_COUNT);
    assert(decoded->vram_rects.size() == 1U && decoded->vram_rects[0].x == 640U);
    assert(decoded->cluts.size() == 1U && decoded->cluts[0].y == 480U);
    assert(decoded->anims.size() == 1U && decoded->anims[0].ticks_per_frame == 4U);
    assert(decoded->frames.size() == 2U && decoded->frames[1].origin_x == -16);

    auto anim = codec.lookup_anim(buf, 400U);
    assert(anim.has_value() && anim->array_index == 0U && anim->anim.frame_count == 2U);
    assert(!codec.lookup_anim(buf, 999U).has_value());

    auto frame = codec.lookup_frame(buf, 301U);
    assert(frame.has_value() && frame->array_index == 1U && frame->frame.u == 32U);
    assert(!codec.lookup_frame(buf, 999U).has_value());

    std::vector<std::uint8_t> truncated(buf.begin(), buf.end() - 4);
    assert(!codec.validate_bundle(truncated).has_value());

    formats::character::Bundle bad = b;
    bad.anims[0].frame_count = 10U;
    assert(!codec.encode_bundle(bad, buf).has_value());
}

void TestVramAndWindowHelpers()
{
    const formats::character::Codec codec(formats_character_api());

    formats_character_vram_query_t vq{};
    vq.x = 704U; // col 11 (11 * 64)
    vq.y = 264U; // row 1, local y = 8
    vq.texel_width = 33U;
    vq.bpp = 4U;
    vq.blend_mode = 1U;
    auto vc = codec.compute_vram_coords(vq);
    assert(vc.has_value());
    assert(vc->in_bounds == 1U);
    assert(vc->page_column == 11U && vc->page_row == 1U);
    assert(vc->texel_offset_x == 0U && vc->texel_offset_y == 8U);
    assert(vc->aligned_words_per_row == 9U);
    assert(vc->clut_aligned == 1U);
    assert(vc->clut_word == ((704U / 16U) | (264U << 6U)));
    assert(vc->tpage_word == ((1U << 5U) | 0x10U | 11U));

    formats_character_vram_query_t bad_bpp = vq;
    bad_bpp.bpp = 24U;
    assert(!codec.compute_vram_coords(bad_bpp).has_value());

    formats_character_window_query_t wq{};
    wq.screen_x = 16;
    wq.screen_y = 24;
    wq.width_px = 160U;
    wq.height_px = 64U;
    wq.tile_size_px = FORMATS_CHARACTER_WINDOW_TILE_PX;
    wq.border_px = 8U;
    auto wr = codec.compute_window_rect(wq);
    assert(wr.has_value());
    assert(wr->inner_x == 24 && wr->inner_y == 32);
    assert(wr->inner_width_px == 144U && wr->inner_height_px == 48U);
    assert(wr->tile_cols == 20U && wr->tile_rows == 8U && wr->total_tiles == 160U);
    assert(wr->aligned == 1U);

    formats_character_window_query_t bad_win = wq;
    bad_win.width_px = 8U;
    assert(!codec.compute_window_rect(bad_win).has_value());
}

void TestDiagnosticInjection()
{
    DiagState state{};
    abi_diagnostic_sink_t sink{};
    sink.header.abi_version = FORMATS_CHARACTER_API_VERSION;
    sink.header.struct_size = sizeof(sink);
    sink.userdata = &state;
    sink.report = RecordDiag;

    const formats::character::Codec codec(formats_character_api(), &sink);
    std::array<std::uint8_t, 4U> bad{};
    auto res = codec.validate_bundle(bad);
    assert(!res.has_value());
    assert(state.reports == 1);
    assert(state.status == ABI_STATUS_CORRUPT_DATA);
    assert(state.module == formats::character::kModuleId);
}
} // namespace

int main()
{
    TestCAbi();
    TestBundleRoundTripAndLookup();
    TestVramAndWindowHelpers();
    TestDiagnosticInjection();
    std::printf("FORMATS_CHARACTER_TEST_OK\n");
    return 0;
}
