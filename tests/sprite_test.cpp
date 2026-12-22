#include "formats/sprite/abi.h"
#include "formats/sprite/facade.hpp"

#include <cassert>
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
    ++state->reports;
    state->status = record->status;
    state->module = record->module_id;
}

void TestCAbi()
{
    static_assert(offsetof(formats_sprite_api_t, header) == 0);
    static_assert(offsetof(formats_sprite_sheet_desc_t, header) == 0);
    static_assert(offsetof(formats_sprite_frame_t, header) == 0);
    static_assert(offsetof(formats_sprite_clip_t, header) == 0);
    static_assert(offsetof(formats_sprite_clip_frame_t, header) == 0);

    const formats_sprite_api_t* api = formats_sprite_api();
    assert(api != nullptr);
    assert(api->header.abi_version == FORMATS_SPRITE_API_VERSION);
    assert(api->header.struct_size == sizeof(formats_sprite_api_t));
    assert(formats::sprite::api_compatible(api));

    formats_sprite_api_t bad_api = *api;
    bad_api.header.abi_version = ABI_MAKE_VERSION(2, 0, 0);
    assert(!formats::sprite::api_compatible(&bad_api));
}

void TestRoundTripAndLookup()
{
    const formats::sprite::Codec codec(formats_sprite_api());
    assert(codec.valid());

    formats::sprite::Sheet sheet{};
    sheet.desc = {256U, 128U, 2U, 1U, 2U, 0U};
    sheet.frames = {
        {101U, 0U, 0U, 32U, 48U, 16, 46, 2U, 0U},
        {102U, 32U, 0U, 32U, 48U, 16, 46, 2U, FORMATS_SPRITE_FRAME_FLAG_FLIP_H},
    };
    sheet.clips = {{500U, 0U, 2U, FORMATS_SPRITE_CLIP_FLAG_LOOP}};
    sheet.clip_frames = {{0U, 6U}, {1U, 8U}};

    std::vector<std::uint8_t> small_buf(8U, 0U);
    auto too_small = codec.encode_sheet(sheet, small_buf);
    assert(!too_small.has_value());
    assert(too_small.error().status == ABI_STATUS_BUFFER_TOO_SMALL);

    const std::size_t expected =
        FORMATS_SPRITE_HEADER_BYTES + (2U * FORMATS_SPRITE_FRAME_RECORD_BYTES) +
        FORMATS_SPRITE_CLIP_RECORD_BYTES + (2U * FORMATS_SPRITE_CLIP_FRAME_RECORD_BYTES);
    std::vector<std::uint8_t> buf(expected, 0U);
    auto written = codec.encode_sheet(sheet, buf);
    assert(written.has_value() && *written == expected);

    auto decoded = codec.decode_sheet(buf);
    assert(decoded.has_value());
    assert(decoded->desc.sheet_width == 256U);
    assert(decoded->desc.sheet_height == 128U);
    assert(decoded->frames.size() == 2U);
    assert(decoded->frames[1].frame_id == 102U);
    assert(decoded->frames[1].pivot_y == 46);
    assert(decoded->frames[1].flags == FORMATS_SPRITE_FRAME_FLAG_FLIP_H);
    assert(decoded->clips.size() == 1U && decoded->clips[0].clip_id == 500U);
    assert(decoded->clip_frames[1].duration_ticks == 8U);

    auto frame = codec.find_frame(buf, 102U);
    assert(frame.has_value() && frame->array_index == 1U && frame->frame.x == 32U);
    assert(codec.find_frame(buf, 999U).error().status == ABI_STATUS_NOT_FOUND);

    auto clip = codec.find_clip(buf, 500U);
    assert(clip.has_value() && clip->array_index == 0U && clip->clip.frame_ref_count == 2U);
    assert(codec.find_clip(buf, 999U).error().status == ABI_STATUS_NOT_FOUND);

    formats_sprite_index_request_t idx_req{};
    idx_req.header = sdk::header_for<formats_sprite_index_request_t>(FORMATS_SPRITE_API_VERSION);
    idx_req.data = buf.data();
    idx_req.data_size = buf.size();
    idx_req.index = 0U;
    formats_sprite_frame_result_t idx_res{};
    assert(formats_sprite_api()->get_frame_at(&idx_req, &idx_res) == ABI_STATUS_OK);
    assert(idx_res.frame.frame_id == 101U);

    formats::sprite::Sheet bad_bounds = sheet;
    bad_bounds.frames[0].x = 240U;
    bad_bounds.frames[0].w = 32U;
    assert(codec.encode_sheet(bad_bounds, buf).error().status == ABI_STATUS_INVALID_ARGUMENT);

    buf[0] ^= 0xFFU;
    assert(codec.validate_sheet(buf).error().status == ABI_STATUS_CORRUPT_DATA);
}

void TestDiagnostics()
{
    DiagState state{};
    abi_diagnostic_sink_t sink{};
    sink.header.abi_version = FORMATS_SPRITE_API_VERSION;
    sink.header.struct_size = sizeof(sink);
    sink.userdata = &state;
    sink.report = RecordDiag;

    formats::sprite::Codec codec(formats_sprite_api(), &sink);
    std::vector<std::uint8_t> bad(4U, 0U);
    assert(!codec.validate_sheet(bad).has_value());
    assert(state.reports == 1 && state.module == formats::sprite::kModuleId);
}
} // namespace

int main()
{
    TestCAbi();
    TestRoundTripAndLookup();
    TestDiagnostics();
    std::printf("FORMATS_SPRITE_TEST_OK\n");
    return 0;
}
