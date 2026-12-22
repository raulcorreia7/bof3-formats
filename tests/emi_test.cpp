#include "formats/emi/abi.h"
#include "formats/emi/facade.hpp"

#include <array>
#include <cassert>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <vector>

namespace
{
constexpr std::uint32_t kTestVersion = 7U;
constexpr std::uint32_t kVramRamPtr = 0x80100000U;
constexpr std::uint32_t kVramFirst4 = 0x1E000200U;
constexpr std::uint32_t kSepRamPtr = 0x80120000U;
constexpr std::uint32_t kSepFirst4 = 0x53455170U;
constexpr std::size_t kPayloadABytes = 128U;
constexpr std::size_t kPayloadBBytes = 2100U;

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

void TestPackInspectExtract(std::uint32_t kind)
{
    const formats_emi_api_t* api = formats_emi_api();
    assert(api != nullptr);
    const formats::emi::Codec codec(api);
    assert(codec.valid());

    std::vector<std::uint8_t> payload_a(kPayloadABytes);
    for (std::size_t i = 0; i < payload_a.size(); ++i)
    {
        payload_a[i] = static_cast<std::uint8_t>((i * 3U + 11U) & 0xFFU);
    }
    std::vector<std::uint8_t> payload_b(kPayloadBBytes);
    for (std::size_t i = 0; i < payload_b.size(); ++i)
    {
        payload_b[i] = static_cast<std::uint8_t>((i * 7U + 5U) & 0xFFU);
    }
    std::array<formats_emi_pack_entry_t, 2> entries{};
    entries[0] = {payload_a.data(), payload_a.size(), kVramRamPtr, kVramFirst4,
                  FORMATS_EMI_TYPE_VRAM, 0U};
    entries[1] = {payload_b.data(), payload_b.size(), kSepRamPtr, kSepFirst4,
                  FORMATS_EMI_TYPE_SEP, 0U};

    std::vector<std::uint8_t> small_buf(FORMATS_EMI_SECTOR_BYTES);
    auto need = codec.pack(kind, kTestVersion, entries, small_buf);
    assert(!need.has_value());
    assert(need.error().status == ABI_STATUS_BUFFER_TOO_SMALL);

    const std::size_t expected_bytes =
        FORMATS_EMI_SECTOR_BYTES + FORMATS_EMI_SECTOR_BYTES + (2U * FORMATS_EMI_SECTOR_BYTES);
    std::vector<std::uint8_t> archive(expected_bytes, 0xAAU);
    auto packed = codec.pack(kind, kTestVersion, entries, archive);
    assert(packed.has_value() && *packed == expected_bytes);

    auto info = codec.inspect(archive);
    assert(info.has_value());
    assert(info->kind == kind);
    assert(info->version == kTestVersion);
    assert(info->entry_count == 2U);
    assert(info->sector_bytes == FORMATS_EMI_SECTOR_BYTES);

    auto valid = codec.validate(archive);
    assert(valid.has_value() && valid->valid);

    auto entry0 = codec.read_entry(archive, 0U);
    assert(entry0.has_value());
    assert(entry0->offset == FORMATS_EMI_SECTOR_BYTES);
    assert(entry0->size == kPayloadABytes);
    assert(entry0->file_type == FORMATS_EMI_TYPE_VRAM);
    assert(entry0->ram_ptr == kVramRamPtr);

    auto sep = codec.find_by_type(archive, FORMATS_EMI_TYPE_SEP, 0U);
    assert(sep.has_value());
    assert(sep->index == 1U);
    assert(sep->offset == (2U * FORMATS_EMI_SECTOR_BYTES));
    assert(sep->size == kPayloadBBytes);

    assert(!codec.find_by_type(archive, FORMATS_EMI_TYPE_SEP, 1U).has_value());
    assert(!codec.read_entry(archive, 2U).has_value());

    std::vector<std::uint8_t> out_a(kPayloadABytes);
    auto got_a = codec.extract_entry(archive, 0U, out_a);
    assert(got_a.has_value() && *got_a == kPayloadABytes && out_a == payload_a);

    std::vector<std::uint8_t> out_b(kPayloadBBytes);
    auto got_b = codec.extract_entry(archive, 1U, out_b);
    assert(got_b.has_value() && *got_b == kPayloadBBytes && out_b == payload_b);

    std::vector<std::uint8_t> truncated(archive.begin(), archive.end() - 2050);
    auto bad_valid = codec.validate(truncated);
    assert(bad_valid.has_value() && !bad_valid->valid && bad_valid->failing_entry == 1U);
}

void TestDiagnosticsAndBounds()
{
    DiagState state{};
    abi_diagnostic_sink_t sink{};
    sink.header.abi_version = FORMATS_EMI_API_VERSION;
    sink.header.struct_size = sizeof(sink);
    sink.userdata = &state;
    sink.report = RecordDiag;

    const formats::emi::Codec codec(formats_emi_api(), &sink);
    std::array<std::uint8_t, 8> tiny{};
    auto bad = codec.inspect(tiny);
    assert(!bad.has_value());
    assert(bad.error().status == ABI_STATUS_CORRUPT_DATA);
    assert(state.reports == 1 && state.module == formats::emi::kModuleId);
}
} // namespace

int main()
{
    TestPackInspectExtract(FORMATS_EMI_KIND_EMI);
    TestPackInspectExtract(FORMATS_EMI_KIND_VEMI);
    TestDiagnosticsAndBounds();
    std::printf("FORMATS_EMI_TEST_OK\n");
    return 0;
}
