#include <formats/str/abi.h>
#include <formats/str/facade.hpp>

#include <array>
#include <cassert>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>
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
    state->reports++;
    state->status = record->status;
    state->module = record->module_id;
}

void WriteLe16(std::uint8_t* p, std::uint16_t v)
{
    p[0] = static_cast<std::uint8_t>(v & 0xFFU);
    p[1] = static_cast<std::uint8_t>((v >> 8U) & 0xFFU);
}

void WriteLe32(std::uint8_t* p, std::uint32_t v)
{
    p[0] = static_cast<std::uint8_t>(v & 0xFFU);
    p[1] = static_cast<std::uint8_t>((v >> 8U) & 0xFFU);
    p[2] = static_cast<std::uint8_t>((v >> 16U) & 0xFFU);
    p[3] = static_cast<std::uint8_t>((v >> 24U) & 0xFFU);
}

void FillStrHeader(std::uint8_t* p, std::uint16_t idx, std::uint16_t count, std::uint32_t frame,
                   std::uint32_t demuxed, std::uint16_t w, std::uint16_t h, std::uint16_t ver)
{
    WriteLe32(p + 0x00U, FORMATS_STR_MDEC_MAGIC);
    WriteLe16(p + 0x04U, idx);
    WriteLe16(p + 0x06U, count);
    WriteLe32(p + 0x08U, frame);
    WriteLe32(p + 0x0CU, demuxed);
    WriteLe16(p + 0x10U, w);
    WriteLe16(p + 0x12U, h);
    WriteLe16(p + 0x16U, ver);
}

void TestCAbi()
{
    static_assert(offsetof(formats_str_api_t, header) == 0);
    static_assert(offsetof(formats_str_parse_header_request_t, header) == 0);
    static_assert(offsetof(formats_str_demux_sector_result_t, header) == 0);
    static_assert(offsetof(formats_str_reassembler_t, header) == 0);
    const auto* api = formats_str_api();
    assert(api != nullptr && formats::str::api_compatible(api));
    formats_str_api_t bad = *api;
    bad.header.abi_version = ABI_MAKE_VERSION(2, 0, 0);
    assert(!formats::str::api_compatible(&bad));
}

void TestParseAndDemux()
{
    const formats::str::Codec codec(formats_str_api());
    std::array<std::uint8_t, FORMATS_STR_RAW_SECTOR_BYTES> raw{};
    raw[15] = 2U;
    raw[16] = 1U;
    raw[17] = 3U;
    raw[18] = FORMATS_STR_SUBMODE_VIDEO | FORMATS_STR_SUBMODE_FORM2;
    FillStrHeader(raw.data() + 24U, 0U, 2U, 11U, 3000U, 320U, 240U, 2U);

    auto hdr = codec.parse_chunk_header(std::span<const std::uint8_t>(raw).subspan(24U, 32U));
    assert(hdr.has_value());
    assert(hdr->magic == FORMATS_STR_MDEC_MAGIC && hdr->type == FORMATS_STR_MDEC_TYPE);
    assert(hdr->chunk_index == 0U && hdr->chunk_count == 2U && hdr->frame_index == 11U);
    assert(hdr->demuxed_size == 3000U && hdr->width == 320U && hdr->height == 240U);
    assert(hdr->version == 2U);

    auto demux = codec.demux_sector(raw);
    assert(demux.has_value());
    assert(demux->kind == FORMATS_STR_SECTOR_VIDEO && demux->has_str_header == 1U);
    assert(demux->payload_offset == 24U && demux->is_form2 == 1U && demux->channel == 3U);

    std::array<std::uint8_t, FORMATS_STR_XA_SECTOR_BYTES> xa{};
    xa[2] = FORMATS_STR_SUBMODE_AUDIO | FORMATS_STR_SUBMODE_EOF;
    auto xa_demux = codec.demux_sector(xa);
    assert(xa_demux.has_value() && xa_demux->kind == FORMATS_STR_SECTOR_AUDIO);
    assert(xa_demux->payload_offset == 8U && xa_demux->is_eof == 1U);

    xa[2] = FORMATS_STR_SUBMODE_DATA;
    auto data_demux = codec.demux_sector(xa);
    assert(data_demux.has_value() && data_demux->kind == FORMATS_STR_SECTOR_DATA);
}

void TestReassembly()
{
    const formats::str::Codec codec(formats_str_api());
    formats_str_reassembler_t state{};
    assert(codec.reset_reassembler(state).has_value());

    constexpr std::uint32_t kFrameSize = 2500U;
    std::vector<std::uint8_t> frame_buf(kFrameSize, 0U);
    std::array<std::uint8_t, FORMATS_STR_XA_SECTOR_BYTES> s0{};
    std::array<std::uint8_t, FORMATS_STR_XA_SECTOR_BYTES> s1{};
    s0[2] = FORMATS_STR_SUBMODE_VIDEO;
    s1[2] = FORMATS_STR_SUBMODE_VIDEO;
    FillStrHeader(s0.data() + 8U, 0U, 2U, 5U, kFrameSize, 320U, 240U, 3U);
    FillStrHeader(s1.data() + 8U, 1U, 2U, 5U, kFrameSize, 320U, 240U, 3U);
    std::memset(s0.data() + 8U + 32U, 0xAA, FORMATS_STR_CHUNK_DATA_BYTES);
    std::memset(s1.data() + 8U + 32U, 0xBB, kFrameSize - FORMATS_STR_CHUNK_DATA_BYTES);

    // Push out of order and duplicate.
    auto r1 = codec.push_video_chunk(state, s1, frame_buf);
    assert(r1.has_value() && r1->frame_complete == 0U && r1->frame_dropped == 0U);
    auto rdup = codec.push_video_chunk(state, s1, frame_buf);
    assert(rdup.has_value() && rdup->duplicate_chunk == 1U && rdup->frame_complete == 0U);
    auto r0 = codec.push_video_chunk(state, s0, frame_buf);
    assert(r0.has_value() && r0->frame_complete == 1U && r0->completed_frame_index == 5U);
    assert(r0->completed_size == kFrameSize && r0->completed_width == 320U);
    assert(r0->completed_height == 240U && r0->completed_version == 3U);
    assert(frame_buf[0] == 0xAA && frame_buf[FORMATS_STR_CHUNK_DATA_BYTES - 1U] == 0xAA);
    assert(frame_buf[FORMATS_STR_CHUNK_DATA_BYTES] == 0xBB && frame_buf[kFrameSize - 1U] == 0xBB);

    // Frame switch drops incomplete frame.
    assert(codec.push_video_chunk(state, s0, frame_buf).has_value());
    FillStrHeader(s1.data() + 8U, 0U, 1U, 6U, 128U, 160U, 120U, 2U);
    auto rdrop = codec.push_video_chunk(state, s1, frame_buf);
    assert(rdrop.has_value() && rdrop->frame_dropped == 1U && rdrop->frame_complete == 1U);
    assert(rdrop->completed_frame_index == 6U);
}

void TestDiagnostics()
{
    DiagState state{};
    abi_diagnostic_sink_t sink{};
    sink.header.abi_version = FORMATS_STR_API_VERSION;
    sink.header.struct_size = sizeof(sink);
    sink.userdata = &state;
    sink.report = RecordDiag;
    formats::str::Codec codec(formats_str_api(), &sink);
    std::array<std::uint8_t, 16> bad{};
    assert(!codec.parse_chunk_header(bad).has_value());
    assert(state.reports == 1 && state.module == formats::str::kModuleId);
}
} // namespace

int main()
{
    TestCAbi();
    TestParseAndDemux();
    TestReassembly();
    TestDiagnostics();
    std::printf("FORMATS_STR_TEST_OK\n");
    return 0;
}
