#include "formats/exe/abi.h"
#include "formats/exe/facade.hpp"

#include <array>
#include <cassert>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <span>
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
    static_assert(offsetof(formats_exe_api_t, header) == 0);
    static_assert(offsetof(formats_exe_header_t, header) == 0);
    static_assert(offsetof(formats_exe_overlay_header_t, header) == 0);
    static_assert(offsetof(formats_exe_buffer_request_t, header) == 0);

    const formats_exe_api_t* api = formats_exe_api();
    assert(api != nullptr);
    assert(api->header.abi_version == FORMATS_EXE_API_VERSION);
    assert(api->header.struct_size == sizeof(formats_exe_api_t));
    assert(formats::exe::api_compatible(api));

    formats_exe_api_t bad = *api;
    bad.header.abi_version = ABI_MAKE_VERSION(2, 0, 0);
    assert(!formats::exe::api_compatible(&bad));
    bad = *api;
    bad.header.struct_size = 8U;
    assert(!formats::exe::api_compatible(&bad));

    formats_exe_buffer_request_t req{};
    formats_exe_validate_result_t res{};
    assert(api->validate_image(&req, &res) == ABI_STATUS_INVALID_ARGUMENT);
}

void TestPsxExeRoundTripAndSlices()
{
    const formats::exe::Codec codec(formats_exe_api());
    assert(codec.valid());

    formats::exe::ExeHeader hdr{};
    hdr.initial_pc = 0x80010100U;
    hdr.initial_gp = 0x80080000U;
    hdr.load_address = 0x80010000U;
    hdr.data_address = 0x80020000U;
    hdr.data_size = 0x40U;
    hdr.bss_address = 0x80021000U;
    hdr.bss_size = 0x200U;
    hdr.sp_base = 0x801FFFF0U;
    hdr.sp_offset = 0x0U;
    hdr.marker = "Sony Computer Entertainment Inc. for North America area";

    const std::array<std::uint8_t, 16U> payload = {
        0x78U, 0x56U, 0x34U, 0x12U, 0x01U, 0x02U, 0x03U, 0x04U,
        0xEFU, 0xBEU, 0xADU, 0xDEU, 0x00U, 0x00U, 0x00U, 0x00U,
    };

    std::vector<std::uint8_t> image(FORMATS_EXE_HEADER_BYTES + payload.size(), 0U);
    auto encoded = codec.encode_image(hdr, payload, image);
    assert(encoded.has_value());
    assert(*encoded == image.size());

    auto valid = codec.validate_image(image);
    assert(valid.has_value() && valid->valid);
    assert(valid->payload_offset == FORMATS_EXE_HEADER_BYTES);
    assert(valid->payload_size == payload.size());

    auto decoded = codec.decode_header(image);
    assert(decoded.has_value());
    assert(decoded->initial_pc == hdr.initial_pc);
    assert(decoded->initial_gp == hdr.initial_gp);
    assert(decoded->load_address == hdr.load_address);
    assert(decoded->text_size == payload.size());
    assert(decoded->data_address == hdr.data_address);
    assert(decoded->data_size == hdr.data_size);
    assert(decoded->bss_address == hdr.bss_address);
    assert(decoded->bss_size == hdr.bss_size);
    assert(decoded->sp_base == hdr.sp_base);
    assert(decoded->sp_offset == hdr.sp_offset);
    assert(decoded->marker == hdr.marker);

    auto slice = codec.resolve_ram_slice(image, 0x80010008U, 4U);
    assert(slice.has_value());
    assert(slice->file_offset == FORMATS_EXE_HEADER_BYTES + 8U);
    assert(slice->length == 4U);

    auto word = codec.read_ram_word(image, 0x80010000U);
    assert(word.has_value() && *word == 0x12345678U);
    word = codec.read_ram_word(image, 0x80010008U);
    assert(word.has_value() && *word == 0xDEADBEEFU);

    assert(!codec.resolve_ram_slice(image, 0x8000FFFCU, 4U).has_value());
    assert(!codec.resolve_ram_slice(image, 0x8001000EU, 4U).has_value());

    std::vector<std::uint8_t> truncated(image.begin(), image.end() - 1);
    valid = codec.validate_image(truncated);
    assert(valid.has_value() && !valid->valid);
    assert(!codec.decode_header(truncated).has_value());

    std::vector<std::uint8_t> bad_magic = image;
    bad_magic[0] = 'X';
    assert(!codec.decode_header(bad_magic).has_value());

    std::vector<std::uint8_t> tiny(8U, 0U);
    assert(!codec.encode_image(hdr, payload, tiny).has_value());
}

void TestOverlayHeader()
{
    const formats::exe::Codec codec(formats_exe_api());

    formats::exe::OverlayHeader ov{};
    ov.overlay_id = formats::exe::kScenarioModuleBase;
    ov.load_address = formats::exe::kScenarioWindowAddr;
    ov.text_size = 128U;
    ov.bss_size = 64U;
    ov.entry_offset = 16U;
    ov.flags = 0x03U;

    std::vector<std::uint8_t> buf(FORMATS_EXE_OVERLAY_HEADER_BYTES + ov.text_size, 0xAAU);
    auto written = codec.encode_overlay_header(ov, buf);
    assert(written.has_value() && *written == FORMATS_EXE_OVERLAY_HEADER_BYTES);

    auto valid = codec.validate_overlay(buf);
    assert(valid.has_value() && valid->valid);
    assert(valid->payload_offset == FORMATS_EXE_OVERLAY_HEADER_BYTES);
    assert(valid->payload_size == ov.text_size);

    auto decoded = codec.decode_overlay_header(buf);
    assert(decoded.has_value());
    assert(decoded->magic == FORMATS_EXE_OVERLAY_MAGIC);
    assert(decoded->format_version == FORMATS_EXE_OVERLAY_FORMAT_VERSION);
    assert(decoded->overlay_id == ov.overlay_id);
    assert(decoded->load_address == ov.load_address);
    assert(decoded->text_size == ov.text_size);
    assert(decoded->bss_size == ov.bss_size);
    assert(decoded->entry_offset == ov.entry_offset);
    assert(decoded->flags == ov.flags);

    buf.resize(FORMATS_EXE_OVERLAY_HEADER_BYTES + ov.text_size - 4U);
    assert(!codec.decode_overlay_header(buf).has_value());

    formats::exe::OverlayHeader bad_entry = ov;
    bad_entry.entry_offset = ov.text_size;
    std::array<std::uint8_t, FORMATS_EXE_OVERLAY_HEADER_BYTES> hdr_buf{};
    assert(!codec.encode_overlay_header(bad_entry, hdr_buf).has_value());

    formats::exe::OverlayHeader bad_ver = ov;
    bad_ver.format_version = 99U;
    assert(!codec.encode_overlay_header(bad_ver, hdr_buf).has_value());
}

void TestDiagnosticInjection()
{
    DiagState state{};
    abi_diagnostic_sink_t sink{};
    sink.header.abi_version = FORMATS_EXE_API_VERSION;
    sink.header.struct_size = sizeof(sink);
    sink.userdata = &state;
    sink.report = RecordDiag;

    const formats::exe::Codec codec(formats_exe_api(), &sink);
    std::array<std::uint8_t, 4U> bad{};
    auto res = codec.decode_header(bad);
    assert(!res.has_value());
    assert(state.reports == 1);
    assert(state.status == ABI_STATUS_CORRUPT_DATA);
    assert(state.module == formats::exe::kModuleId);

    const formats::exe::Codec null_codec(nullptr, &sink);
    auto res2 = null_codec.validate_image(bad);
    assert(!res2.has_value());
    assert(state.reports == 2);
}
} // namespace

int main()
{
    TestCAbi();
    TestPsxExeRoundTripAndSlices();
    TestOverlayHeader();
    TestDiagnosticInjection();
    std::printf("FORMATS_EXE_TEST_OK\n");
    return 0;
}
