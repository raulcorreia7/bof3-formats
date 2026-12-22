#include <formats/disc/abi.h>
#include <formats/disc/facade.hpp>

#include <array>
#include <cassert>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string_view>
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

void WriteBe16(std::uint8_t* p, std::uint16_t v)
{
    p[0] = static_cast<std::uint8_t>((v >> 8U) & 0xFFU);
    p[1] = static_cast<std::uint8_t>(v & 0xFFU);
}

void WriteBe32(std::uint8_t* p, std::uint32_t v)
{
    p[0] = static_cast<std::uint8_t>((v >> 24U) & 0xFFU);
    p[1] = static_cast<std::uint8_t>((v >> 16U) & 0xFFU);
    p[2] = static_cast<std::uint8_t>((v >> 8U) & 0xFFU);
    p[3] = static_cast<std::uint8_t>(v & 0xFFU);
}

void WriteBoth32(std::uint8_t* p, std::uint32_t v)
{
    WriteLe32(p, v);
    WriteBe32(p + 4U, v);
}

std::size_t WriteDirRecord(std::uint8_t* dst, std::uint32_t lba, std::uint32_t size,
                           std::uint8_t flags, std::string_view name, bool with_xa)
{
    const std::size_t name_len = name.size();
    const std::size_t pad = (name_len % 2U == 0U) ? 1U : 0U;
    const std::size_t rec_len = 33U + name_len + pad + (with_xa ? 14U : 0U);
    std::memset(dst, 0, rec_len);
    dst[0] = static_cast<std::uint8_t>(rec_len);
    WriteBoth32(dst + 2U, lba);
    WriteBoth32(dst + 10U, size);
    dst[25] = flags;
    dst[32] = static_cast<std::uint8_t>(name_len);
    if (name_len > 0U)
    {
        std::memcpy(dst + 33U, name.data(), name_len);
    }
    if (with_xa)
    {
        std::uint8_t* xa = dst + 33U + name_len + pad;
        WriteBe16(xa + 0U, 0U);
        WriteBe16(xa + 2U, 0U);
        WriteBe16(xa + 4U, 0x1000U);
        xa[6] = 'X';
        xa[7] = 'A';
        xa[8] = 1U;
    }
    return rec_len;
}

void TestCAbi()
{
    static_assert(offsetof(formats_disc_api_t, header) == 0);
    static_assert(offsetof(formats_disc_lba_to_msf_request_t, header) == 0);
    static_assert(offsetof(formats_disc_sector_validate_result_t, header) == 0);
    static_assert(offsetof(formats_disc_pvd_result_t, header) == 0);
    const auto* api = formats_disc_api();
    assert(api != nullptr && formats::disc::api_compatible(api));
    formats_disc_api_t bad = *api;
    bad.header.abi_version = ABI_MAKE_VERSION(2, 0, 0);
    assert(!formats::disc::api_compatible(&bad));
}

void TestMsfConversion()
{
    const formats::disc::Codec codec(formats_disc_api());
    auto d = codec.lba_to_msf(0U, false);
    assert(d.has_value() && d->minute == 0U && d->second == 2U && d->frame == 0U);
    auto b = codec.lba_to_msf(12345U, true);
    assert(b.has_value() && b->is_bcd == 1U);
    auto lba = codec.msf_to_lba(*b);
    assert(lba.has_value() && *lba == 12345U);
    assert(!codec.msf_to_lba(formats_disc_msf_t{0U, 1U, 0U, 0U}).has_value());
    assert(!codec.msf_to_lba(formats_disc_msf_t{0x0AU, 0x02U, 0x00U, 1U}).has_value());
}

void TestSectorSealValidateAndRead()
{
    const formats::disc::Codec codec(formats_disc_api());
    std::array<std::uint8_t, FORMATS_DISC_RAW_SECTOR_BYTES> sec{};
    std::memset(sec.data() + 1U, 0xFF, 10U);
    sec[12] = 0x00U;
    sec[13] = 0x02U;
    sec[14] = 0x00U;
    sec[15] = 2U;
    sec[16] = 1U;
    sec[17] = 2U;
    sec[18] = 0x08U;
    for (std::size_t i = 0; i < FORMATS_DISC_ISO_SECTOR_BYTES; ++i)
    {
        sec[24U + i] = static_cast<std::uint8_t>((i * 37U) & 0xFFU);
    }
    assert(codec.seal_sector(sec).has_value());
    auto v = codec.validate_sector(sec);
    assert(v.has_value() && v->has_sync == 1U && v->mode == 2U && v->is_form2 == 0U);
    assert(v->edc_valid == 1U && v->ecc_valid == 1U);
    sec[100] ^= 1U;
    auto bad = codec.validate_sector(sec);
    assert(bad.has_value() && bad->edc_valid == 0U && bad->ecc_valid == 0U);
    sec[100] ^= 1U;

    std::vector<std::uint8_t> out(FORMATS_DISC_ISO_SECTOR_BYTES, 0U);
    auto rd = codec.read_sector(sec, 0U, out, false);
    assert(rd.has_value() && rd->bytes_written == FORMATS_DISC_ISO_SECTOR_BYTES);
    assert(rd->file == 1U && rd->channel == 2U && rd->address_bcd.second == 0x02U);
    assert(std::memcmp(out.data(), sec.data() + 24U, FORMATS_DISC_ISO_SECTOR_BYTES) == 0);
}

void TestCueParser()
{
    const formats::disc::Codec codec(formats_disc_api());
    constexpr std::string_view kCue =
        "REM sample disc\n"
        "FILE \"GAME.BIN\" BINARY\n"
        "  TRACK 01 MODE2/2352\n"
        "    INDEX 01 00:00:00\n"
        "  TRACK 02 AUDIO\n"
        "    PREGAP 00:02:00\n"
        "    INDEX 00 05:00:00\n"
        "    INDEX 01 05:02:00\n";
    std::array<formats_disc_cue_track_t, 4> tracks{};
    auto res = codec.parse_cue(kCue, tracks);
    assert(res.has_value() && res->track_count == 2U && res->tracks_written == 2U);
    assert(tracks[0].number == 1U && tracks[0].mode == FORMATS_DISC_TRACK_MODE2_2352);
    assert(std::string_view(tracks[0].file) == "GAME.BIN" && tracks[0].index01 == 0U);
    assert(tracks[1].number == 2U && tracks[1].mode == FORMATS_DISC_TRACK_AUDIO);
    assert(tracks[1].has_pregap == 1U && tracks[1].pregap == 150U);
    assert(tracks[1].has_index00 == 1U && tracks[1].index00 == 5U * 60U * 75U);
    assert(tracks[1].index01 == (5U * 60U + 2U) * 75U);
}

void TestIso9660AndXa()
{
    const formats::disc::Codec codec(formats_disc_api());
    std::vector<std::uint8_t> image(20U * FORMATS_DISC_RAW_SECTOR_BYTES, 0U);
    auto sector_data = [&](std::uint32_t lba) -> std::uint8_t* {
        std::uint8_t* sec = image.data() + (lba * FORMATS_DISC_RAW_SECTOR_BYTES);
        sec[15] = 2U;
        return sec + 24U;
    };

    std::uint8_t* pvd = sector_data(FORMATS_DISC_PVD_SECTOR);
    pvd[0] = 1U;
    std::memcpy(pvd + 1U, "CD001", 5U);
    pvd[6] = 1U;
    std::memset(pvd + 8U, ' ', 32U);
    std::memcpy(pvd + 8U, "PLAYSTATION", 11U);
    std::memset(pvd + 40U, ' ', 32U);
    std::memcpy(pvd + 40U, "TEST_DISC", 9U);
    WriteBoth32(pvd + 80U, 20U);
    WriteLe16(pvd + 128U, 2048U);
    WriteBe16(pvd + 130U, 2048U);
    WriteDirRecord(pvd + 156U, 18U, 2048U, FORMATS_DISC_ISO_FLAG_DIRECTORY,
                   std::string_view("\0", 1U), false);

    std::uint8_t* root = sector_data(18U);
    std::size_t off = 0U;
    off += WriteDirRecord(root + off, 18U, 2048U, FORMATS_DISC_ISO_FLAG_DIRECTORY,
                          std::string_view("\0", 1U), false);
    off += WriteDirRecord(root + off, 18U, 2048U, FORMATS_DISC_ISO_FLAG_DIRECTORY,
                          std::string_view("\1", 1U), false);
    WriteDirRecord(root + off, 19U, 2048U, FORMATS_DISC_ISO_FLAG_DIRECTORY, "MOVIE", false);

    std::uint8_t* movie = sector_data(19U);
    WriteDirRecord(movie, 19U, 4096U, 0U, "INTRO.STR;1", true);

    auto pvd_res = codec.parse_pvd(image);
    assert(pvd_res.has_value() && pvd_res->is_raw_image == 1U);
    assert(std::string_view(pvd_res->system_id) == "PLAYSTATION");
    assert(std::string_view(pvd_res->volume_id) == "TEST_DISC");
    assert(pvd_res->root.lba == 18U && pvd_res->root.is_directory == 1U);

    auto entry = codec.lookup_path(image, "/movie/intro.str");
    assert(entry.has_value());
    assert(entry->lba == 19U && entry->size == 4096U && entry->is_xa_stream == 1U);
    assert(entry->xa.valid == 1U && entry->xa.file_number == 1U);
    assert(std::string_view(entry->name, entry->name_length) == "INTRO.STR");
    assert(!codec.lookup_path(image, "/movie/../bad").has_value());
    assert(!codec.lookup_path(image, "/missing.bin").has_value());
}

void TestDiagnostics()
{
    DiagState state{};
    abi_diagnostic_sink_t sink{};
    sink.header.abi_version = FORMATS_DISC_API_VERSION;
    sink.header.struct_size = sizeof(sink);
    sink.userdata = &state;
    sink.report = RecordDiag;
    formats::disc::Codec codec(formats_disc_api(), &sink);
    assert(!codec.msf_to_lba(formats_disc_msf_t{0U, 0U, 0U, 0U}).has_value());
    assert(state.reports == 1 && state.module == formats::disc::kModuleId);
}
} // namespace

int main()
{
    TestCAbi();
    TestMsfConversion();
    TestSectorSealValidateAndRead();
    TestCueParser();
    TestIso9660AndXa();
    TestDiagnostics();
    std::printf("FORMATS_DISC_TEST_OK\n");
    return 0;
}
