#include "formats/memcard/abi.h"
#include "formats/memcard/facade.hpp"

#include <array>
#include <cassert>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <span>
#include <vector>

namespace
{
std::uint64_t Fnv1a(const std::uint8_t* data, std::size_t size)
{
    std::uint64_t hash = 0xcbf29ce484222325ULL;
    for (std::size_t i = 0; i < size; ++i)
    {
        hash ^= data[i];
        hash *= 0x100000001b3ULL;
    }
    return hash;
}

struct DiagState
{
    int reports = 0;
    abi_status_t status = ABI_STATUS_OK;
    std::uint32_t module = 0;
};

void RecordDiag(void* userdata, const abi_diagnostic_record_t* record)
{
    auto* state = static_cast<DiagState*>(userdata);
    state->reports++;
    state->status = record->status;
    state->module = record->module_id;
}

void TestCAbi()
{
    static_assert(sizeof(abi_header_t) == 8);
    static_assert(offsetof(abi_header_t, abi_version) == 0);
    static_assert(offsetof(abi_header_t, struct_size) == 4);
    static_assert(offsetof(formats_memcard_api_t, header) == 0);
    static_assert(offsetof(formats_memcard_checksum_request_t, header) == 0);
    static_assert(offsetof(formats_memcard_checksum_result_t, header) == 0);

    const formats_memcard_api_t* api = formats_memcard_api();
    assert(api != nullptr);
    assert(api->header.abi_version == FORMATS_MEMCARD_API_VERSION);
    assert(api->header.struct_size == sizeof(formats_memcard_api_t));
    assert(formats::memcard::api_compatible(api));

    formats_memcard_api_t bad_api = *api;
    bad_api.header.abi_version = ABI_MAKE_VERSION(2, 0, 0);
    assert(!formats::memcard::api_compatible(&bad_api));
    bad_api = *api;
    bad_api.header.struct_size = 8;
    assert(!formats::memcard::api_compatible(&bad_api));

    formats_memcard_checksum_request_t request{};
    formats_memcard_checksum_result_t result{};
    assert(api->frame_checksum(&request, &result) == ABI_STATUS_INVALID_ARGUMENT);
    request.header.abi_version = FORMATS_MEMCARD_API_VERSION;
    request.header.struct_size = static_cast<std::uint32_t>(sizeof(request));
    std::array<std::uint8_t, FORMATS_MEMCARD_FRAME_BYTES> frame{};
    frame.fill(1U);
    frame[127] = 0U;
    request.frame = frame.data();
    request.frame_size = frame.size();
    assert(api->frame_checksum(&request, &result) == ABI_STATUS_OK);
    assert(result.checksum == 1U);
    request.frame_size = frame.size() - 1U;
    assert(api->frame_checksum(&request, &result) == ABI_STATUS_INVALID_ARGUMENT);
}

void TestBlankCardAndSlots()
{
    const auto* api = formats_memcard_api();
    assert(api != nullptr);
    const formats::memcard::Codec codec(api);
    assert(codec.valid());

    std::vector<std::uint8_t> card(FORMATS_MEMCARD_CARD_BYTES, 0U);
    assert(codec.format_blank(card).has_value());
    assert(Fnv1a(card.data(), card.size()) == 0xdcf163e71e7152bULL);
    assert(card[0] == 'M' && card[1] == 'C');
    assert(card[127] == 14U);
    assert(card[FORMATS_MEMCARD_FRAME_BYTES + 127] == 160U);

    auto valid = codec.validate_image(card);
    assert(valid.has_value() && *valid);
    card[1] = 'X';
    valid = codec.validate_image(card);
    assert(valid.has_value() && !*valid);
    card[1] = 'C';

    auto slot = codec.read_slot(card, 1U);
    assert(slot.has_value());
    assert(!slot->occupied && slot->writable_single_block && slot->filename.empty());

    assert(codec.write_slot_entry(card, 2U, "BASLUS-00422BOF30001").has_value());
    assert(Fnv1a(card.data(), card.size()) == 0x10195ad5abb65b07ULL);
    assert(card[(2U * FORMATS_MEMCARD_FRAME_BYTES) + 127U] == 11U);
    slot = codec.read_slot(card, 2U);
    assert(slot.has_value());
    assert(slot->occupied && slot->writable_single_block);
    assert(slot->filename == "BASLUS-00422BOF30001");

    assert(!codec.read_slot(card, 0U).has_value());
    assert(!codec.read_slot(card, 16U).has_value());
    assert(!codec.write_slot_entry(card, 0U, "bad").has_value());
    assert(codec.frame_checksum(std::span<const std::uint8_t>(card).subspan(
                FORMATS_MEMCARD_FRAME_BYTES, FORMATS_MEMCARD_FRAME_BYTES))
               .has_value());
}

void TestDiagnosticInjection()
{
    const auto* api = formats_memcard_api();
    DiagState state{};
    abi_diagnostic_sink_t sink{};
    sink.header.abi_version = FORMATS_MEMCARD_API_VERSION;
    sink.header.struct_size = sizeof(sink);
    sink.userdata = &state;
    sink.report = RecordDiag;

    formats::memcard::Codec codec(api, &sink);
    std::array<std::uint8_t, FORMATS_MEMCARD_FRAME_BYTES> frame{};
    auto bad = codec.frame_checksum(std::span<const std::uint8_t>(frame).first(10));
    assert(!bad.has_value());
    assert(bad.error().status == ABI_STATUS_INVALID_ARGUMENT);
    assert(state.reports == 1);
    assert(state.status == ABI_STATUS_INVALID_ARGUMENT);
    assert(state.module == formats::memcard::kModuleId);

    formats::memcard::Codec invalid_api(nullptr, &sink);
    auto result = invalid_api.frame_checksum(frame);
    assert(!result.has_value());
    assert(state.reports == 2);
}
} // namespace

int main()
{
    TestCAbi();
    TestBlankCardAndSlots();
    TestDiagnosticInjection();
    std::printf("FORMATS_MEMCARD_TEST_OK blank_fnv=0xdcf163e71e7152b slot2_fnv=0x10195ad5abb65b07\n");
    return 0;
}
