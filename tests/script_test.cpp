#include "formats/script/abi.h"
#include "formats/script/facade.hpp"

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
    static_assert(offsetof(formats_script_api_t, header) == 0);
    static_assert(offsetof(formats_script_stream_header_t, header) == 0);
    static_assert(offsetof(formats_script_table_info_t, header) == 0);

    const formats_script_api_t* api = formats_script_api();
    assert(api != nullptr);
    assert(api->header.abi_version == FORMATS_SCRIPT_API_VERSION);
    assert(api->header.struct_size == sizeof(formats_script_api_t));
    assert(formats::script::api_compatible(api));

    formats_script_api_t bad = *api;
    bad.header.abi_version = ABI_MAKE_VERSION(2, 0, 0);
    assert(!formats::script::api_compatible(&bad));

    formats_script_buffer_request_t req{};
    formats_script_table_info_t info{};
    assert(api->parse_table(&req, &info) == ABI_STATUS_INVALID_ARGUMENT);
}

void TestScriptTableDirectory()
{
    const formats::script::Codec codec(formats_script_api());
    // dir @0: [8, 22]
    // sec0 @8: words [6, 8, 8], records [6,8) [8,14)
    // sec1 @22: word [2], record [2,7)
    const std::vector<std::uint8_t> table = {
        8U,  0U,  0U,  0U,  22U, 0U,  0U,  0U,
        6U,  0U,  8U,  0U,  8U,  0U,
        0x11U, 0x22U, 0x33U, 0x44U, 0x55U, 0x66U, 0x77U, 0x88U,
        2U,  0U,
        0xAAU, 0xBBU, 0xCCU, 0xDDU, 0xEEU,
    };

    auto info = codec.parse_table(table);
    assert(info.has_value() && info->valid);
    assert(info->dir_bytes == 8U);
    assert(info->section_count == 2U);
    assert(info->total_slot_count == 4U);
    assert(info->total_record_count == 3U);

    auto rec0 = codec.lookup_record(table, 0U, 0U);
    assert(rec0.has_value() && rec0->file_offset == 14U && rec0->byte_length == 2U);
    auto rec1 = codec.lookup_record(table, 0U, 1U);
    assert(rec1.has_value() && rec1->file_offset == 16U && rec1->byte_length == 6U);
    auto rec2 = codec.lookup_record(table, 0U, 2U);
    assert(rec2.has_value() && rec2->file_offset == 16U && rec2->byte_length == 6U);
    auto sec1 = codec.lookup_record(table, 1U, 0U);
    assert(sec1.has_value() && sec1->file_offset == 24U && sec1->byte_length == 5U);

    assert(!codec.lookup_record(table, 2U, 0U).has_value());
    assert(!codec.lookup_record(table, 1U, 1U).has_value());

    std::vector<std::uint8_t> bad = table;
    bad[4] = 8U; // non-increasing section offset
    info = codec.parse_table(bad);
    assert(info.has_value() && !info->valid);
}

void TestBytecodeStreamAndValidator()
{
    const formats::script::Codec codec(formats_script_api());

    // offset 0: SET_FLAG 0x0003 (3 bytes)
    // offset 3: WAIT 10 (2 bytes)
    // offset 5: JUMP_IF_FLAG flag=3, target=12 (5 bytes)
    // offset 10: JUMP_TABLE idx=0 (2 bytes)
    // offset 12: END (1 byte)
    // trailing junk byte after END should be ignored when validating
    const std::array<std::uint8_t, 14U> code = {
        FORMATS_SCRIPT_OP_SET_FLAG,     0x03U, 0x00U,
        FORMATS_SCRIPT_OP_WAIT,         10U,
        FORMATS_SCRIPT_OP_JUMP_IF_FLAG, 0x03U, 0x00U, 12U, 0x00U,
        FORMATS_SCRIPT_OP_JUMP_TABLE,   0U,
        FORMATS_SCRIPT_OP_END,
        0xFFU,
    };
    const std::array<std::uint16_t, 2U> jumps = {12U, 3U};
    std::vector<std::uint8_t> stream(FORMATS_SCRIPT_STREAM_HEADER_BYTES + 4U + code.size(), 0U);

    auto written = codec.encode_stream(0x01U, jumps, code, stream);
    assert(written.has_value() && *written == stream.size());

    auto hdr = codec.parse_stream_header(stream);
    assert(hdr.has_value());
    assert(hdr->magic == FORMATS_SCRIPT_STREAM_MAGIC);
    assert(hdr->jump_count == 2U);
    assert(hdr->code_offset == FORMATS_SCRIPT_STREAM_HEADER_BYTES + 4U);
    assert(hdr->code_size == code.size());

    auto jt = codec.read_jump_table(stream);
    assert(jt.has_value() && jt->size() == 2U);
    assert((*jt)[0] == 12U && (*jt)[1] == 3U);

    auto val = codec.validate_stream(stream);
    assert(val.has_value() && val->valid && val->terminated_by_end);
    assert(val->instruction_count == 5U);
    assert(val->jump_instruction_count == 2U);

    std::uint32_t cursor = 0U;
    std::uint32_t seen = 0U;
    bool saw_end = false;
    while (!saw_end)
    {
        auto inst = codec.step_instruction(stream, cursor);
        assert(inst.has_value());
        seen += 1U;
        if (inst->is_end)
        {
            saw_end = true;
        }
        else
        {
            cursor = inst->next_cursor;
        }
    }
    assert(seen == 5U);

    // Truncated operand
    const std::array<std::uint8_t, 2U> trunc_code = {FORMATS_SCRIPT_OP_SET_FLAG, 0x01U};
    std::vector<std::uint8_t> trunc_buf(FORMATS_SCRIPT_STREAM_HEADER_BYTES + trunc_code.size(), 0U);
    assert(codec.encode_stream(0U, {}, trunc_code, trunc_buf).has_value());
    val = codec.validate_stream(trunc_buf);
    assert(val.has_value() && !val->valid);
    assert(val->error_offset == 0U);
    assert(val->error_status == ABI_STATUS_CORRUPT_DATA);

    // Out-of-range inline jump
    const std::array<std::uint8_t, 4U> bad_jmp = {
        FORMATS_SCRIPT_OP_JUMP, 99U, 0U, FORMATS_SCRIPT_OP_END,
    };
    std::vector<std::uint8_t> bad_jmp_buf(FORMATS_SCRIPT_STREAM_HEADER_BYTES + bad_jmp.size(), 0U);
    assert(codec.encode_stream(0U, {}, bad_jmp, bad_jmp_buf).has_value());
    val = codec.validate_stream(bad_jmp_buf);
    assert(val.has_value() && !val->valid);
    assert(val->error_offset == 0U);

    // Missing END opcode
    const std::array<std::uint8_t, 2U> no_end = {FORMATS_SCRIPT_OP_NOP, FORMATS_SCRIPT_OP_NOP};
    std::vector<std::uint8_t> no_end_buf(FORMATS_SCRIPT_STREAM_HEADER_BYTES + no_end.size(), 0U);
    assert(codec.encode_stream(0U, {}, no_end, no_end_buf).has_value());
    val = codec.validate_stream(no_end_buf);
    assert(val.has_value() && !val->valid && !val->terminated_by_end);
}

void TestDiagnosticInjection()
{
    DiagState state{};
    abi_diagnostic_sink_t sink{};
    sink.header.abi_version = FORMATS_SCRIPT_API_VERSION;
    sink.header.struct_size = sizeof(sink);
    sink.userdata = &state;
    sink.report = RecordDiag;

    const formats::script::Codec codec(formats_script_api(), &sink);
    std::array<std::uint8_t, 2U> short_buf{};
    auto res = codec.parse_stream_header(short_buf);
    assert(!res.has_value());
    assert(state.reports == 1);
    assert(state.status == ABI_STATUS_CORRUPT_DATA);
    assert(state.module == formats::script::kModuleId);
}
} // namespace

int main()
{
    TestCAbi();
    TestScriptTableDirectory();
    TestBytecodeStreamAndValidator();
    TestDiagnosticInjection();
    std::printf("FORMATS_SCRIPT_TEST_OK\n");
    return 0;
}
