#include "script_internal.hpp"

namespace
{
using namespace formats::script::detail;

bool RequestValid(const abi_header_t* header, std::size_t minimum_size) noexcept
{
    return abi_header_compatible(header, FORMATS_SCRIPT_API_VERSION,
                                 static_cast<std::uint32_t>(minimum_size)) != 0;
}

abi_status_t ParseTableImpl(const formats_script_buffer_request_t* request,
                            formats_script_table_info_t* result) noexcept
{
    if (result == nullptr || request == nullptr ||
        !RequestValid(&request->header, sizeof(*request)))
    {
        return ABI_STATUS_INVALID_ARGUMENT;
    }
    return ParseScriptTable(request->data, request->data_size, result);
}

abi_status_t LookupRecordImpl(const formats_script_record_request_t* request,
                              formats_script_record_result_t* result) noexcept
{
    if (result == nullptr || request == nullptr ||
        !RequestValid(&request->header, sizeof(*request)))
    {
        return ABI_STATUS_INVALID_ARGUMENT;
    }
    std::size_t offset = 0U;
    std::size_t length = 0U;
    const abi_status_t status = LookupTableRecord(
        request->data, request->data_size, request->section_index, request->slot_index, &offset,
        &length);
    if (status != ABI_STATUS_OK)
    {
        return status;
    }
    *result = formats_script_record_result_t{};
    result->header.abi_version = FORMATS_SCRIPT_API_VERSION;
    result->header.struct_size = static_cast<std::uint32_t>(sizeof(*result));
    result->file_offset = offset;
    result->byte_length = length;
    return ABI_STATUS_OK;
}

abi_status_t EncodeStreamImpl(const formats_script_encode_request_t* request,
                              formats_script_encode_result_t* result) noexcept
{
    if (result == nullptr || request == nullptr ||
        !RequestValid(&request->header, sizeof(*request)))
    {
        return ABI_STATUS_INVALID_ARGUMENT;
    }
    std::size_t written = 0U;
    const abi_status_t status = EncodeBytecodeStream(
        request->flags, request->jump_targets, request->jump_count, request->code,
        request->code_size, request->out_data, request->out_capacity, &written);
    if (status != ABI_STATUS_OK)
    {
        return status;
    }
    *result = formats_script_encode_result_t{};
    result->header.abi_version = FORMATS_SCRIPT_API_VERSION;
    result->header.struct_size = static_cast<std::uint32_t>(sizeof(*result));
    result->bytes_written = written;
    return ABI_STATUS_OK;
}

abi_status_t ParseStreamHeaderImpl(const formats_script_buffer_request_t* request,
                                   formats_script_stream_header_t* result) noexcept
{
    if (result == nullptr || request == nullptr ||
        !RequestValid(&request->header, sizeof(*request)))
    {
        return ABI_STATUS_INVALID_ARGUMENT;
    }
    return ParseStreamHeader(request->data, request->data_size, result);
}

abi_status_t ReadJumpTableImpl(const formats_script_jumps_request_t* request,
                               formats_script_jumps_result_t* result) noexcept
{
    if (result == nullptr || request == nullptr ||
        !RequestValid(&request->header, sizeof(*request)))
    {
        return ABI_STATUS_INVALID_ARGUMENT;
    }
    std::size_t written = 0U;
    const abi_status_t status = ReadJumpTable(request->data, request->data_size,
                                              request->out_targets, request->target_capacity,
                                              &written);
    if (status != ABI_STATUS_OK)
    {
        return status;
    }
    *result = formats_script_jumps_result_t{};
    result->header.abi_version = FORMATS_SCRIPT_API_VERSION;
    result->header.struct_size = static_cast<std::uint32_t>(sizeof(*result));
    result->targets_written = written;
    return ABI_STATUS_OK;
}

abi_status_t StepInstructionImpl(const formats_script_step_request_t* request,
                                 formats_script_step_result_t* result) noexcept
{
    if (result == nullptr || request == nullptr ||
        !RequestValid(&request->header, sizeof(*request)))
    {
        return ABI_STATUS_INVALID_ARGUMENT;
    }
    return StepInstruction(request->data, request->data_size, request->cursor, result);
}

abi_status_t ValidateStreamImpl(const formats_script_buffer_request_t* request,
                                formats_script_validate_result_t* result) noexcept
{
    if (result == nullptr || request == nullptr ||
        !RequestValid(&request->header, sizeof(*request)))
    {
        return ABI_STATUS_INVALID_ARGUMENT;
    }
    return ValidateBytecodeStream(request->data, request->data_size, result);
}

constexpr formats_script_api_t kApi = {
    .header = {.abi_version = FORMATS_SCRIPT_API_VERSION,
               .struct_size = static_cast<std::uint32_t>(sizeof(formats_script_api_t))},
    .parse_table = &ParseTableImpl,
    .lookup_record = &LookupRecordImpl,
    .encode_stream = &EncodeStreamImpl,
    .parse_stream_header = &ParseStreamHeaderImpl,
    .read_jump_table = &ReadJumpTableImpl,
    .step_instruction = &StepInstructionImpl,
    .validate_stream = &ValidateStreamImpl,
};
} // namespace

extern "C" FORMATS_SCRIPT_PUBLIC const formats_script_api_t* formats_script_api(void)
{
    return &kApi;
}
