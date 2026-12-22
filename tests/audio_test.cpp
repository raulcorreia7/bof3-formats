#include <formats/audio/abi.h>
#include <formats/audio/facade.hpp>

#include <array>
#include <cassert>
#include <cmath>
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

void PushLe(std::vector<std::uint8_t>& out, std::uint32_t v, std::size_t n)
{
    for (std::size_t i = 0; i < n; ++i)
    {
        out.push_back(static_cast<std::uint8_t>((v >> (i * 8U)) & 0xFFU));
    }
}

void PushBe(std::vector<std::uint8_t>& out, std::uint32_t v, std::size_t n)
{
    for (std::size_t i = 0; i < n; ++i)
    {
        out.push_back(static_cast<std::uint8_t>((v >> ((n - 1U - i) * 8U)) & 0xFFU));
    }
}

void PushLe16(std::vector<std::uint8_t>& o, std::uint16_t v) { PushLe(o, v, 2U); }
void PushLe32(std::vector<std::uint8_t>& o, std::uint32_t v) { PushLe(o, v, 4U); }
void PushBe16(std::vector<std::uint8_t>& o, std::uint16_t v) { PushBe(o, v, 2U); }
void PushBe24(std::vector<std::uint8_t>& o, std::uint32_t v) { PushBe(o, v, 3U); }
void PushBe32(std::vector<std::uint8_t>& o, std::uint32_t v) { PushBe(o, v, 4U); }

void TestCAbi()
{
    static_assert(offsetof(formats_audio_api_t, header) == 0);
    static_assert(offsetof(formats_audio_adpcm_decode_request_t, header) == 0);
    static_assert(offsetof(formats_audio_xa_decode_result_t, header) == 0);
    static_assert(offsetof(formats_audio_vab_parse_request_t, header) == 0);
    static_assert(offsetof(formats_audio_seq_event_result_t, header) == 0);

    const formats_audio_api_t* api = formats_audio_api();
    assert(api != nullptr);
    assert(formats::audio::api_compatible(api));
    formats_audio_api_t bad = *api;
    bad.header.abi_version = ABI_MAKE_VERSION(2, 0, 0);
    assert(!formats::audio::api_compatible(&bad));
}

void TestAdpcmDecodeEncode()
{
    const formats::audio::Codec codec(formats_audio_api());
    std::array<std::uint8_t, FORMATS_AUDIO_ADPCM_BLOCK_BYTES> block{};
    block[0] = 0x18U;
    block[1] = FORMATS_AUDIO_ADPCM_FLAG_END | FORMATS_AUDIO_ADPCM_FLAG_REPEAT;
    block[2] = 0x77U;
    std::array<std::int16_t, FORMATS_AUDIO_ADPCM_BLOCK_SAMPLES> pcm{};
    auto dec = codec.decode_adpcm_block(block, pcm);
    assert(dec.has_value());
    assert(dec->sample_count == FORMATS_AUDIO_ADPCM_BLOCK_SAMPLES);
    assert(dec->flags == (FORMATS_AUDIO_ADPCM_FLAG_END | FORMATS_AUDIO_ADPCM_FLAG_REPEAT));
    assert(dec->shift == 8U && dec->filter == 1U);
    assert(pcm[0] == 112 && pcm[1] == 217 && pcm[2] == 203);

    std::array<std::uint8_t, FORMATS_AUDIO_ADPCM_BLOCK_BYTES> reencoded{};
    auto enc = codec.encode_adpcm_block(pcm, FORMATS_AUDIO_ADPCM_FLAG_LOOP_START, reencoded);
    assert(enc.has_value());
    assert(enc->bytes_written == FORMATS_AUDIO_ADPCM_BLOCK_BYTES);
    assert(reencoded[1] == FORMATS_AUDIO_ADPCM_FLAG_LOOP_START);
    std::array<std::int16_t, FORMATS_AUDIO_ADPCM_BLOCK_SAMPLES> pcm2{};
    auto dec2 = codec.decode_adpcm_block(reencoded, pcm2);
    assert(dec2.has_value());
    assert(pcm2 == pcm);

    // Multi-block stream round-trip stability.
    std::array<std::int16_t, FORMATS_AUDIO_ADPCM_BLOCK_SAMPLES> sine{};
    for (std::size_t i = 0; i < sine.size(); ++i)
    {
        sine[i] = static_cast<std::int16_t>(std::sin(static_cast<double>(i) * 0.25) * 16000.0);
    }
    std::array<std::uint8_t, FORMATS_AUDIO_ADPCM_BLOCK_BYTES> sblk{};
    assert(codec.encode_adpcm_block(sine, 0U, sblk).has_value());
    std::array<std::int16_t, FORMATS_AUDIO_ADPCM_BLOCK_SAMPLES> first{};
    assert(codec.decode_adpcm_block(sblk, first).has_value());
    assert(codec.encode_adpcm_block(first, 0U, sblk).has_value());
    std::array<std::int16_t, FORMATS_AUDIO_ADPCM_BLOCK_SAMPLES> second{};
    assert(codec.decode_adpcm_block(sblk, second).has_value());
    assert(second == first);
}

void TestXaSector4And8Bit()
{
    const formats::audio::Codec codec(formats_audio_api());
    std::array<std::uint8_t, FORMATS_AUDIO_XA_SECTOR_BYTES> sector{};
    std::vector<std::int16_t> out(FORMATS_AUDIO_XA_MAX_SAMPLES_PER_SECTOR, 0);

    // 4-bit stereo 37800 Hz golden vector (matches psx-formats xa.rs).
    sector[0] = 1U;
    sector[1] = 2U;
    sector[2] = FORMATS_AUDIO_XA_SUBMODE_AUDIO;
    sector[3] = 0x01U;
    sector[8U + 4U] = 0x0CU;
    sector[8U + 5U] = 0x0CU;
    sector[8U + 16U] = 0x53U;
    auto res4s = codec.decode_xa_sector(sector, out);
    assert(res4s.has_value());
    assert(res4s->channels == 2U && res4s->sample_rate_hz == FORMATS_AUDIO_XA_RATE_HIGH_HZ);
    assert(res4s->bits_per_sample == 4U && res4s->frame_count == 18U * 112U);
    assert(res4s->sample_count == 18U * 112U * 2U);
    assert(out[0] == 3 && out[1] == 5 && out[2] == 0 && out[3] == 0);

    // 4-bit mono 18900 Hz.
    sector.fill(0U);
    sector[2] = FORMATS_AUDIO_XA_SUBMODE_AUDIO;
    sector[3] = 0x04U;
    sector[8U + 4U] = 0x0CU;
    sector[8U + 16U] = 0x04U;
    auto res4m = codec.decode_xa_sector(sector, out);
    assert(res4m.has_value());
    assert(res4m->channels == 1U && res4m->sample_rate_hz == FORMATS_AUDIO_XA_RATE_LOW_HZ);
    assert(res4m->frame_count == 18U * 224U);
    assert(out[0] == 4);

    // 8-bit stereo 37800 Hz.
    sector.fill(0U);
    sector[2] = FORMATS_AUDIO_XA_SUBMODE_AUDIO;
    sector[3] = 0x11U;
    sector[8U + 4U] = 0x08U;
    sector[8U + 5U] = 0x08U;
    sector[8U + 16U] = 0x07U;
    sector[8U + 17U] = 0xFBU;
    auto res8s = codec.decode_xa_sector(sector, out);
    assert(res8s.has_value());
    assert(res8s->channels == 2U && res8s->bits_per_sample == 8U);
    assert(res8s->frame_count == 18U * 56U);
    assert(out[0] == 7 && out[1] == -5);

    // 8-bit mono 18900 Hz.
    sector.fill(0U);
    sector[2] = FORMATS_AUDIO_XA_SUBMODE_AUDIO;
    sector[3] = 0x14U;
    sector[8U + 4U] = 0x08U;
    sector[8U + 16U] = 0x09U;
    auto res8m = codec.decode_xa_sector(sector, out);
    assert(res8m.has_value());
    assert(res8m->channels == 1U && res8m->bits_per_sample == 8U);
    assert(res8m->sample_rate_hz == FORMATS_AUDIO_XA_RATE_LOW_HZ);
    assert(res8m->frame_count == 18U * 112U && out[0] == 9);
}

void TestVabParser()
{
    const formats::audio::Codec codec(formats_audio_api());
    std::vector<std::uint8_t> vb(32U, 0U);
    vb[1U] = FORMATS_AUDIO_ADPCM_FLAG_LOOP_START;
    vb[16U + 1U] = FORMATS_AUDIO_ADPCM_FLAG_END | FORMATS_AUDIO_ADPCM_FLAG_REPEAT;

    std::vector<std::uint8_t> vh;
    vh.insert(vh.end(), {'p', 'B', 'A', 'V'});
    PushLe32(vh, 7U); PushLe32(vh, 42U);
    const std::uint32_t hdr_size = 0x820U + (16U * 32U) + (256U * 2U);
    PushLe32(vh, hdr_size + static_cast<std::uint32_t>(vb.size()));
    PushLe16(vh, 0U); PushLe16(vh, 1U); PushLe16(vh, 1U); PushLe16(vh, 1U);
    vh.insert(vh.end(), {127U, 64U, 0U, 0U});
    PushLe32(vh, 0U);

    // 128 programs, program 1 declares 1 tone.
    for (std::size_t p = 0; p < 128U; ++p)
    {
        const std::uint8_t tones = (p == 1U) ? 1U : 0U;
        vh.insert(vh.end(), {tones, 100U, 1U, 0U, 64U, 0U});
        PushLe16(vh, 0U);
        PushLe32(vh, 0U);
        PushLe32(vh, 0U);
    }
    // 16 tone slots, slot 0 is live.
    for (std::size_t t = 0; t < 16U; ++t)
    {
        vh.insert(vh.end(), {1U, FORMATS_AUDIO_VAB_TONE_MODE_REVERB, 120U, 64U, 60U, 0U, 0U, 127U,
                             0U, 0U, 0U, 0U, 0U, 0U, 0U, 0U});
        PushLe16(vh, 0x80FFU);
        PushLe16(vh, 0x1FFCU);
        PushLe16(vh, (t == 0U) ? 1U : 0U);
        PushLe16(vh, (t == 0U) ? 1U : 0U);
        PushLe32(vh, 0U);
        PushLe32(vh, 0U);
    }
    // 256 size entries (index 1 = 32 bytes / 8 = 4 units).
    for (std::size_t i = 0; i < 256U; ++i)
    {
        PushLe16(vh, (i == 1U) ? 4U : 0U);
    }
    assert(vh.size() == hdr_size);

    std::array<formats_audio_vab_program_t, 128> progs{};
    std::array<formats_audio_vab_tone_t, 16> tones{};
    std::array<formats_audio_vab_vag_t, 2> vags{};
    auto res = codec.parse_vab_header(vh, vb, progs, tones, vags);
    assert(res.has_value());
    assert(res->version == 7U && res->id == 42U && res->program_count == 1U);
    assert(res->usable_tones == 1U && res->vag_count == 1U);
    assert(progs[1].tones == 1U && progs[1].vol == 100U);
    assert(tones[0].vag == 1 && tones[0].program == 1 && tones[0].adsr1 == 0x80FFU);
    assert(vags[1].offset == 0U && vags[1].size == 32U && vags[1].has_end == 1U);
    assert(vags[1].has_loop == 1U && vags[1].loop_start_frame == 0U && vags[1].loop_end_frame == 56U);
}

void TestSeqAndSep()
{
    const formats::audio::Codec codec(formats_audio_api());
    const std::vector<std::uint8_t> score = {0x00U, 0x90U, 0x3CU, 0x64U, 0x18U, 0x3EU,
                                             0x50U, 0x18U, 0x80U, 0x3CU, 0x00U, 0x00U,
                                             0xFFU, 0x2FU, 0x00U};
    std::vector<std::uint8_t> sep;
    sep.insert(sep.end(), {'p', 'Q', 'E', 'S'});
    PushBe16(sep, 0U); PushBe16(sep, 7U); PushBe16(sep, 48U); PushBe24(sep, 500000U);
    sep.push_back(4U); sep.push_back(2U);
    PushBe32(sep, static_cast<std::uint32_t>(score.size()));
    sep.insert(sep.end(), score.begin(), score.end());

    std::array<formats_audio_seq_info_t, 2> infos{};
    auto parsed = codec.parse_seq_header(sep, FORMATS_AUDIO_SEQ_FORMAT_AUTO, infos);
    assert(parsed.has_value());
    assert(parsed->format == FORMATS_AUDIO_SEQ_FORMAT_SEP && parsed->sequence_count == 1U);
    assert(infos[0].seq_id == 7U && infos[0].resolution == 48U && infos[0].tempo_us == 500000U);

    auto ev0 = codec.read_seq_event(score, 0U, 0U);
    assert(ev0.has_value() && ev0->status == 0x90U && ev0->data1 == 0x3CU && ev0->data2 == 0x64U);
    auto ev1 = codec.read_seq_event(score, ev0->next_offset, ev0->next_running_status);
    assert(ev1.has_value() && ev1->status_byte == 0U && ev1->status == 0x90U && ev1->delta == 0x18U);
    auto val = codec.validate_seq(sep, FORMATS_AUDIO_SEQ_FORMAT_AUTO);
    assert(val.has_value() && val->valid == 1U && val->event_count == 4U);

    std::vector<std::uint8_t> seq;
    seq.insert(seq.end(), {'p', 'Q', 'E', 'S'});
    PushBe32(seq, 1U); PushBe16(seq, 96U); PushBe24(seq, 400000U);
    seq.push_back(3U); seq.push_back(2U);
    seq.insert(seq.end(), score.begin(), score.end());
    auto seq_parsed = codec.parse_seq_header(seq, FORMATS_AUDIO_SEQ_FORMAT_AUTO, infos);
    assert(seq_parsed.has_value() && seq_parsed->format == FORMATS_AUDIO_SEQ_FORMAT_SEQ);
    assert(infos[0].resolution == 96U && infos[0].tempo_us == 400000U);
    auto seq_val = codec.validate_seq(seq, FORMATS_AUDIO_SEQ_FORMAT_AUTO);
    assert(seq_val.has_value() && seq_val->valid == 1U);
}

void TestDiagnostics()
{
    DiagState state{};
    abi_diagnostic_sink_t sink{};
    sink.header.abi_version = FORMATS_AUDIO_API_VERSION;
    sink.header.struct_size = sizeof(sink);
    sink.userdata = &state;
    sink.report = RecordDiag;

    formats::audio::Codec codec(formats_audio_api(), &sink);
    std::array<std::uint8_t, 4> short_buf{};
    std::array<std::int16_t, FORMATS_AUDIO_ADPCM_BLOCK_SAMPLES> pcm{};
    assert(!codec.decode_adpcm_block(short_buf, pcm).has_value());
    assert(state.reports == 1 && state.module == formats::audio::kModuleId);
}
} // namespace

int main()
{
    TestCAbi();
    TestAdpcmDecodeEncode();
    TestXaSector4And8Bit();
    TestVabParser();
    TestSeqAndSep();
    TestDiagnostics();
    std::printf("FORMATS_AUDIO_TEST_OK\n");
    return 0;
}
