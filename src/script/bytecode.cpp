#include "script_internal.hpp"

#include <cstring>
#include <limits>

namespace formats::script::detail
{
namespace
{
bool OpcodeLayout(std::uint8_t opcode, std::size_t* out_operand_bytes, bool* out_is_end,
                  bool* out_is_jump) noexcept
{
    *out_is_end = false;
    *out_is_jump = false;
    switch (opcode)
    {
    case FORMATS_SCRIPT_OP_NOP:
    case FORMATS_SCRIPT_OP_ADVANCE_CHAPTER:
        *out_operand_bytes = kOperandBytesNone;
        return true;
    case FORMATS_SCRIPT_OP_END:
        *out_operand_bytes = kOperandBytesNone;
        *out_is_end = true;
        return true;
    case FORMATS_SCRIPT_OP_WAIT:
    case FORMATS_SCRIPT_OP_SET_MODE:
        *out_operand_bytes = kOperandBytesByte;
        return true;
    case FORMATS_SCRIPT_OP_SET_FLAG:
    case FORMATS_SCRIPT_OP_CLEAR_FLAG:
    case FORMATS_SCRIPT_OP_SHOW_MSG:
    case FORMATS_SCRIPT_OP_CALL_EVENT:
        *out_operand_bytes = kOperandBytesWord16;
        return true;
    case FORMATS_SCRIPT_OP_JUMP:
        *out_operand_bytes = kOperandBytesWord16;
        *out_is_jump = true;
        return true;
    case FORMATS_SCRIPT_OP_JUMP_IF_FLAG:
        *out_operand_bytes = kOperandBytesTwoWords16;
        *out_is_jump = true;
        return true;
    case FORMATS_SCRIPT_OP_JUMP_TABLE:
        *out_operand_bytes = kOperandBytesByte;
        *out_is_jump = true;
        return true;
    default:
        return false;
    }
}

std::uint16_t JumpTargetAt(const std::uint8_t* data, std::size_t index) noexcept
{
    return ReadLe16(data + FORMATS_SCRIPT_STREAM_HEADER_BYTES +
                    (index * FORMATS_SCRIPT_JUMP_ENTRY_BYTES));
}
} // namespace

abi_status_t EncodeBytecodeStream(std::uint16_t flags, const std::uint16_t* jump_targets,
                                  std::size_t jump_count, const std::uint8_t* code,
                                  std::size_t code_size, std::uint8_t* out_data,
                                  std::size_t out_capacity, std::size_t* out_written) noexcept
{
    if (out_data == nullptr || out_written == nullptr ||
        (jump_targets == nullptr && jump_count > 0U) || (code == nullptr && code_size > 0U))
        return ABI_STATUS_INVALID_ARGUMENT;
    if (jump_count > std::numeric_limits<std::uint16_t>::max() ||
        code_size > std::numeric_limits<std::uint32_t>::max())
        return ABI_STATUS_INVALID_ARGUMENT;
    const std::size_t jump_bytes = jump_count * FORMATS_SCRIPT_JUMP_ENTRY_BYTES;
    if (jump_bytes > (std::numeric_limits<std::uint16_t>::max() - FORMATS_SCRIPT_STREAM_HEADER_BYTES))
        return ABI_STATUS_INVALID_ARGUMENT;
    const std::size_t code_offset = FORMATS_SCRIPT_STREAM_HEADER_BYTES + jump_bytes;
    if (code_offset > out_capacity || code_size > (out_capacity - code_offset))
        return ABI_STATUS_BUFFER_TOO_SMALL;
    for (std::size_t i = 0U; i < jump_count; ++i)
        if (static_cast<std::size_t>(jump_targets[i]) >= code_size)
            return ABI_STATUS_INVALID_ARGUMENT;

    WriteLe32(out_data + kOffMagic, FORMATS_SCRIPT_STREAM_MAGIC);
    WriteLe16(out_data + kOffVersion, FORMATS_SCRIPT_STREAM_VERSION);
    WriteLe16(out_data + kOffFlags, flags);
    WriteLe16(out_data + kOffJumpCount, static_cast<std::uint16_t>(jump_count));
    WriteLe16(out_data + kOffCodeOffset, static_cast<std::uint16_t>(code_offset));
    WriteLe32(out_data + kOffCodeSize, static_cast<std::uint32_t>(code_size));
    for (std::size_t i = 0U; i < jump_count; ++i)
        WriteLe16(out_data + FORMATS_SCRIPT_STREAM_HEADER_BYTES +
                      (i * FORMATS_SCRIPT_JUMP_ENTRY_BYTES),
                  jump_targets[i]);
    if (code_size > 0U)
        std::memcpy(out_data + code_offset, code, code_size);
    *out_written = code_offset + code_size;
    return ABI_STATUS_OK;
}

abi_status_t ParseStreamHeader(const std::uint8_t* data, std::size_t size,
                               formats_script_stream_header_t* out) noexcept
{
    if (data == nullptr || out == nullptr)
        return ABI_STATUS_INVALID_ARGUMENT;
    if (size < FORMATS_SCRIPT_STREAM_HEADER_BYTES)
        return ABI_STATUS_CORRUPT_DATA;
    const std::uint32_t magic = ReadLe32(data + kOffMagic);
    const std::uint16_t version = ReadLe16(data + kOffVersion);
    if (magic != FORMATS_SCRIPT_STREAM_MAGIC)
        return ABI_STATUS_CORRUPT_DATA;
    if (version != FORMATS_SCRIPT_STREAM_VERSION)
        return ABI_STATUS_UNSUPPORTED;
    const std::uint16_t jump_count = ReadLe16(data + kOffJumpCount);
    const std::uint16_t code_offset = ReadLe16(data + kOffCodeOffset);
    const std::uint32_t code_size = ReadLe32(data + kOffCodeSize);
    const std::size_t min_offset =
        FORMATS_SCRIPT_STREAM_HEADER_BYTES +
        (static_cast<std::size_t>(jump_count) * FORMATS_SCRIPT_JUMP_ENTRY_BYTES);
    if (static_cast<std::size_t>(code_offset) < min_offset ||
        static_cast<std::size_t>(code_offset) > size ||
        static_cast<std::size_t>(code_size) > (size - static_cast<std::size_t>(code_offset)))
        return ABI_STATUS_CORRUPT_DATA;

    *out = formats_script_stream_header_t{};
    out->header.abi_version = FORMATS_SCRIPT_API_VERSION;
    out->header.struct_size = static_cast<std::uint32_t>(sizeof(*out));
    out->magic = magic;
    out->format_version = version;
    out->flags = ReadLe16(data + kOffFlags);
    out->jump_count = jump_count;
    out->code_offset = code_offset;
    out->code_size = code_size;
    return ABI_STATUS_OK;
}

abi_status_t ReadJumpTable(const std::uint8_t* data, std::size_t size, std::uint16_t* out_targets,
                           std::size_t target_capacity, std::size_t* out_written) noexcept
{
    if (out_written == nullptr)
        return ABI_STATUS_INVALID_ARGUMENT;
    formats_script_stream_header_t hdr{};
    const abi_status_t status = ParseStreamHeader(data, size, &hdr);
    if (status != ABI_STATUS_OK)
        return status;
    if (hdr.jump_count > target_capacity)
        return ABI_STATUS_BUFFER_TOO_SMALL;
    if (hdr.jump_count > 0U && out_targets == nullptr)
        return ABI_STATUS_INVALID_ARGUMENT;
    for (std::size_t i = 0U; i < hdr.jump_count; ++i)
    {
        const std::uint16_t target = JumpTargetAt(data, i);
        if (static_cast<std::size_t>(target) >= hdr.code_size)
            return ABI_STATUS_CORRUPT_DATA;
        out_targets[i] = target;
    }
    *out_written = hdr.jump_count;
    return ABI_STATUS_OK;
}

abi_status_t StepInstruction(const std::uint8_t* data, std::size_t size, std::uint32_t cursor,
                             formats_script_step_result_t* out) noexcept
{
    if (out == nullptr)
        return ABI_STATUS_INVALID_ARGUMENT;
    formats_script_stream_header_t hdr{};
    const abi_status_t status = ParseStreamHeader(data, size, &hdr);
    if (status != ABI_STATUS_OK)
        return status;
    if (cursor >= hdr.code_size)
        return ABI_STATUS_NOT_FOUND;
    const std::uint8_t* code = data + hdr.code_offset;
    const std::uint8_t opcode = code[cursor];
    std::size_t operand_bytes = 0U;
    bool is_end = false;
    bool is_jump = false;
    if (!OpcodeLayout(opcode, &operand_bytes, &is_end, &is_jump))
        return ABI_STATUS_UNSUPPORTED;
    if (operand_bytes > (static_cast<std::size_t>(hdr.code_size - cursor) - 1U))
        return ABI_STATUS_CORRUPT_DATA;
    std::uint32_t target_offset = 0U;
    if (opcode == FORMATS_SCRIPT_OP_JUMP)
        target_offset = ReadLe16(code + cursor + 1U);
    else if (opcode == FORMATS_SCRIPT_OP_JUMP_IF_FLAG)
        target_offset = ReadLe16(code + cursor + 1U + kOperandBytesWord16);
    else if (opcode == FORMATS_SCRIPT_OP_JUMP_TABLE)
    {
        const std::uint8_t index = code[cursor + 1U];
        if (index >= hdr.jump_count)
            return ABI_STATUS_CORRUPT_DATA;
        target_offset = JumpTargetAt(data, static_cast<std::size_t>(index));
    }
    if (is_jump && target_offset >= hdr.code_size)
        return ABI_STATUS_CORRUPT_DATA;

    *out = formats_script_step_result_t{};
    out->header.abi_version = FORMATS_SCRIPT_API_VERSION;
    out->header.struct_size = static_cast<std::uint32_t>(sizeof(*out));
    out->opcode = opcode;
    out->operand_size = static_cast<std::uint8_t>(operand_bytes);
    out->is_end = is_end ? 1U : 0U;
    out->is_jump = is_jump ? 1U : 0U;
    out->instruction_offset = cursor;
    out->next_cursor = cursor + 1U + static_cast<std::uint32_t>(operand_bytes);
    out->target_offset = target_offset;
    return ABI_STATUS_OK;
}

abi_status_t ValidateBytecodeStream(const std::uint8_t* data, std::size_t size,
                                    formats_script_validate_result_t* out) noexcept
{
    if (out == nullptr)
        return ABI_STATUS_INVALID_ARGUMENT;
    *out = formats_script_validate_result_t{};
    out->header.abi_version = FORMATS_SCRIPT_API_VERSION;
    out->header.struct_size = static_cast<std::uint32_t>(sizeof(*out));
    formats_script_stream_header_t hdr{};
    const abi_status_t hdr_status = ParseStreamHeader(data, size, &hdr);
    if (hdr_status != ABI_STATUS_OK)
    {
        out->error_status = static_cast<std::uint32_t>(hdr_status);
        return ABI_STATUS_OK;
    }
    for (std::size_t i = 0U; i < hdr.jump_count; ++i)
    {
        if (static_cast<std::size_t>(JumpTargetAt(data, i)) >= hdr.code_size)
        {
            out->error_offset = static_cast<std::uint32_t>(
                FORMATS_SCRIPT_STREAM_HEADER_BYTES + (i * FORMATS_SCRIPT_JUMP_ENTRY_BYTES));
            out->error_status = static_cast<std::uint32_t>(ABI_STATUS_CORRUPT_DATA);
            return ABI_STATUS_OK;
        }
    }
    std::uint32_t cursor = 0U;
    while (cursor < hdr.code_size)
    {
        formats_script_step_result_t step{};
        const abi_status_t status = StepInstruction(data, size, cursor, &step);
        if (status != ABI_STATUS_OK)
        {
            out->error_offset = cursor;
            out->error_status = static_cast<std::uint32_t>(status);
            return ABI_STATUS_OK;
        }
        out->instruction_count += 1U;
        if (step.is_jump != 0U)
            out->jump_instruction_count += 1U;
        if (step.is_end != 0U)
        {
            out->valid = 1U;
            out->terminated_by_end = 1U;
            return ABI_STATUS_OK;
        }
        cursor = step.next_cursor;
    }
    out->error_offset = cursor;
    out->error_status = static_cast<std::uint32_t>(ABI_STATUS_CORRUPT_DATA);
    return ABI_STATUS_OK;
}
} // namespace formats::script::detail
