#pragma once

#include "formats/script/abi.h"
#include <sdk/abi.hpp>

#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>
#include <vector>

namespace formats::script
{
inline constexpr std::uint32_t kModuleId = 0x100FU;
inline constexpr std::size_t kDirWordBytes = FORMATS_SCRIPT_DIR_WORD_BYTES;
inline constexpr std::size_t kTableWordBytes = FORMATS_SCRIPT_TABLE_WORD_BYTES;
inline constexpr std::uint32_t kStreamMagic = FORMATS_SCRIPT_STREAM_MAGIC;
inline constexpr std::uint16_t kStreamVersion = FORMATS_SCRIPT_STREAM_VERSION;
inline constexpr std::size_t kStreamHeaderBytes = FORMATS_SCRIPT_STREAM_HEADER_BYTES;
inline constexpr std::size_t kJumpEntryBytes = FORMATS_SCRIPT_JUMP_ENTRY_BYTES;
inline constexpr std::uint32_t kScenarioCount = FORMATS_SCRIPT_SCENARIO_COUNT;
inline constexpr std::uint32_t kEventSlotCount = FORMATS_SCRIPT_EVENT_SLOT_COUNT;
inline constexpr std::uint32_t kObjectSlotCount = FORMATS_SCRIPT_OBJECT_SLOT_COUNT;
inline constexpr std::size_t kFlagRowBytes = FORMATS_SCRIPT_FLAG_ROW_BYTES;
inline constexpr std::size_t kEventFlagBytes = FORMATS_SCRIPT_EVENT_FLAG_BYTES;

inline bool api_compatible(const formats_script_api_t* api) noexcept
{
    return api != nullptr &&
           sdk::header_compatible(api->header, FORMATS_SCRIPT_API_VERSION,
                                  sizeof(formats_script_api_t)) &&
           api->parse_table != nullptr && api->lookup_record != nullptr &&
           api->encode_stream != nullptr && api->parse_stream_header != nullptr &&
           api->read_jump_table != nullptr && api->step_instruction != nullptr &&
           api->validate_stream != nullptr;
}

struct TableInfo
{
    bool valid = false;
    std::uint32_t dir_bytes = 0U;
    std::uint32_t section_count = 0U;
    std::uint32_t total_slot_count = 0U;
    std::uint32_t total_record_count = 0U;
};

struct RecordSpan
{
    std::size_t file_offset = 0U;
    std::size_t byte_length = 0U;
};

struct StreamHeader
{
    std::uint32_t magic = kStreamMagic;
    std::uint16_t format_version = kStreamVersion;
    std::uint16_t flags = 0U;
    std::uint16_t jump_count = 0U;
    std::uint16_t code_offset = 0U;
    std::uint32_t code_size = 0U;
};

struct Instruction
{
    std::uint8_t opcode = 0U;
    std::uint8_t operand_size = 0U;
    bool is_end = false;
    bool is_jump = false;
    std::uint32_t instruction_offset = 0U;
    std::uint32_t next_cursor = 0U;
    std::uint32_t target_offset = 0U;
};

struct StreamValidation
{
    bool valid = false;
    bool terminated_by_end = false;
    std::uint32_t instruction_count = 0U;
    std::uint32_t jump_instruction_count = 0U;
    std::uint32_t error_offset = 0U;
    abi_status_t error_status = ABI_STATUS_OK;
};

class Codec
{
  public:
    explicit Codec(const formats_script_api_t* api,
                   const abi_diagnostic_sink_t* diagnostics = nullptr) noexcept
        : m_api(api), m_diagnostics(diagnostics)
    {
    }

    [[nodiscard]] bool valid() const noexcept { return api_compatible(m_api); }

    [[nodiscard]] sdk::Result<TableInfo> parse_table(std::span<const std::uint8_t> data) const
    {
        if (!valid())
        {
            return fail(ABI_STATUS_INVALID_STATE, "script API table is incompatible", __FILE__,
                        __LINE__);
        }
        formats_script_buffer_request_t req{};
        req.header = sdk::header_for<formats_script_buffer_request_t>(FORMATS_SCRIPT_API_VERSION);
        req.data = data.data();
        req.data_size = data.size();
        formats_script_table_info_t res{};
        const abi_status_t status = m_api->parse_table(&req, &res);
        if (status != ABI_STATUS_OK)
        {
            return fail(status, "script parse_table failed", __FILE__, __LINE__);
        }
        return TableInfo{res.valid != 0U, res.dir_bytes, res.section_count, res.total_slot_count,
                         res.total_record_count};
    }

    [[nodiscard]] sdk::Result<RecordSpan> lookup_record(std::span<const std::uint8_t> data,
                                                        std::uint32_t section_index,
                                                        std::uint32_t slot_index) const
    {
        if (!valid())
        {
            return fail(ABI_STATUS_INVALID_STATE, "script API table is incompatible", __FILE__,
                        __LINE__);
        }
        formats_script_record_request_t req{};
        req.header = sdk::header_for<formats_script_record_request_t>(FORMATS_SCRIPT_API_VERSION);
        req.data = data.data();
        req.data_size = data.size();
        req.section_index = section_index;
        req.slot_index = slot_index;
        formats_script_record_result_t res{};
        const abi_status_t status = m_api->lookup_record(&req, &res);
        if (status != ABI_STATUS_OK)
        {
            return fail(status, "script lookup_record failed", __FILE__, __LINE__);
        }
        return RecordSpan{res.file_offset, res.byte_length};
    }

    [[nodiscard]] sdk::Result<std::size_t>
    encode_stream(std::uint16_t flags, std::span<const std::uint16_t> jump_targets,
                  std::span<const std::uint8_t> code, std::span<std::uint8_t> out_buffer) const
    {
        if (!valid())
        {
            return fail(ABI_STATUS_INVALID_STATE, "script API table is incompatible", __FILE__,
                        __LINE__);
        }
        formats_script_encode_request_t req{};
        req.header = sdk::header_for<formats_script_encode_request_t>(FORMATS_SCRIPT_API_VERSION);
        req.flags = flags;
        req.jump_targets = jump_targets.data();
        req.jump_count = jump_targets.size();
        req.code = code.data();
        req.code_size = code.size();
        req.out_data = out_buffer.data();
        req.out_capacity = out_buffer.size();
        formats_script_encode_result_t res{};
        const abi_status_t status = m_api->encode_stream(&req, &res);
        if (status != ABI_STATUS_OK)
        {
            return fail(status, "script encode_stream failed", __FILE__, __LINE__);
        }
        return res.bytes_written;
    }

    [[nodiscard]] sdk::Result<StreamHeader>
    parse_stream_header(std::span<const std::uint8_t> data) const
    {
        if (!valid())
        {
            return fail(ABI_STATUS_INVALID_STATE, "script API table is incompatible", __FILE__,
                        __LINE__);
        }
        formats_script_buffer_request_t req{};
        req.header = sdk::header_for<formats_script_buffer_request_t>(FORMATS_SCRIPT_API_VERSION);
        req.data = data.data();
        req.data_size = data.size();
        formats_script_stream_header_t res{};
        const abi_status_t status = m_api->parse_stream_header(&req, &res);
        if (status != ABI_STATUS_OK)
        {
            return fail(status, "script parse_stream_header failed", __FILE__, __LINE__);
        }
        return StreamHeader{res.magic, res.format_version, res.flags,
                            res.jump_count, res.code_offset, res.code_size};
    }

    [[nodiscard]] sdk::Result<std::vector<std::uint16_t>>
    read_jump_table(std::span<const std::uint8_t> data) const
    {
        auto hdr = parse_stream_header(data);
        if (!hdr.has_value())
        {
            return std::unexpected(hdr.error());
        }
        std::vector<std::uint16_t> out(hdr->jump_count);
        formats_script_jumps_request_t req{};
        req.header = sdk::header_for<formats_script_jumps_request_t>(FORMATS_SCRIPT_API_VERSION);
        req.data = data.data();
        req.data_size = data.size();
        req.out_targets = out.data();
        req.target_capacity = out.size();
        formats_script_jumps_result_t res{};
        const abi_status_t status = m_api->read_jump_table(&req, &res);
        if (status != ABI_STATUS_OK)
        {
            return fail(status, "script read_jump_table failed", __FILE__, __LINE__);
        }
        out.resize(res.targets_written);
        return out;
    }

    [[nodiscard]] sdk::Result<Instruction> step_instruction(std::span<const std::uint8_t> data,
                                                            std::uint32_t cursor) const
    {
        if (!valid())
        {
            return fail(ABI_STATUS_INVALID_STATE, "script API table is incompatible", __FILE__,
                        __LINE__);
        }
        formats_script_step_request_t req{};
        req.header = sdk::header_for<formats_script_step_request_t>(FORMATS_SCRIPT_API_VERSION);
        req.data = data.data();
        req.data_size = data.size();
        req.cursor = cursor;
        formats_script_step_result_t res{};
        const abi_status_t status = m_api->step_instruction(&req, &res);
        if (status != ABI_STATUS_OK)
        {
            return fail(status, "script step_instruction failed", __FILE__, __LINE__);
        }
        return Instruction{res.opcode,
                           res.operand_size,
                           res.is_end != 0U,
                           res.is_jump != 0U,
                           res.instruction_offset,
                           res.next_cursor,
                           res.target_offset};
    }

    [[nodiscard]] sdk::Result<StreamValidation>
    validate_stream(std::span<const std::uint8_t> data) const
    {
        if (!valid())
        {
            return fail(ABI_STATUS_INVALID_STATE, "script API table is incompatible", __FILE__,
                        __LINE__);
        }
        formats_script_buffer_request_t req{};
        req.header = sdk::header_for<formats_script_buffer_request_t>(FORMATS_SCRIPT_API_VERSION);
        req.data = data.data();
        req.data_size = data.size();
        formats_script_validate_result_t res{};
        const abi_status_t status = m_api->validate_stream(&req, &res);
        if (status != ABI_STATUS_OK)
        {
            return fail(status, "script validate_stream failed", __FILE__, __LINE__);
        }
        return StreamValidation{res.valid != 0U,
                                res.terminated_by_end != 0U,
                                res.instruction_count,
                                res.jump_instruction_count,
                                res.error_offset,
                                static_cast<abi_status_t>(res.error_status)};
    }

  private:
    [[nodiscard]] std::unexpected<sdk::Error> fail(abi_status_t status, std::string_view message,
                                                   const char* file,
                                                   std::uint32_t line) const noexcept
    {
        sdk::emit_diagnostic(m_diagnostics, ABI_SEVERITY_ERROR, status, kModuleId, message, 0, file,
                             line);
        return std::unexpected(sdk::Error{status, sdk::status_text(status)});
    }

    const formats_script_api_t* m_api;
    const abi_diagnostic_sink_t* m_diagnostics;
};
} // namespace formats::script
