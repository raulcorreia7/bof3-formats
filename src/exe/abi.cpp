#include "exe_internal.hpp"

namespace
{
using namespace formats::exe::detail;

bool RequestValid(const abi_header_t* header, std::size_t minimum_size) noexcept
{
    return abi_header_compatible(header, FORMATS_EXE_API_VERSION,
                                 static_cast<std::uint32_t>(minimum_size)) != 0;
}

abi_status_t ValidateImageImpl(const formats_exe_buffer_request_t* request,
                               formats_exe_validate_result_t* result) noexcept
{
    if (result == nullptr || request == nullptr ||
        !RequestValid(&request->header, sizeof(*request)))
    {
        return ABI_STATUS_INVALID_ARGUMENT;
    }
    *result = formats_exe_validate_result_t{};
    result->header.abi_version = FORMATS_EXE_API_VERSION;
    result->header.struct_size = static_cast<std::uint32_t>(sizeof(*result));
    formats_exe_header_t parsed{};
    if (ParseExeHeader(request->data, request->data_size, &parsed) == ABI_STATUS_OK)
    {
        result->valid = 1U;
        result->payload_offset = FORMATS_EXE_HEADER_BYTES;
        result->payload_size = parsed.text_size;
    }
    return ABI_STATUS_OK;
}

abi_status_t DecodeHeaderImpl(const formats_exe_buffer_request_t* request,
                              formats_exe_header_t* result) noexcept
{
    if (result == nullptr || request == nullptr ||
        !RequestValid(&request->header, sizeof(*request)))
    {
        return ABI_STATUS_INVALID_ARGUMENT;
    }
    return ParseExeHeader(request->data, request->data_size, result);
}

abi_status_t EncodeImageImpl(const formats_exe_encode_request_t* request,
                             formats_exe_encode_result_t* result) noexcept
{
    if (result == nullptr || request == nullptr || request->exe_header == nullptr ||
        !RequestValid(&request->header, sizeof(*request)) ||
        !RequestValid(&request->exe_header->header, sizeof(*request->exe_header)))
    {
        return ABI_STATUS_INVALID_ARGUMENT;
    }
    std::size_t written = 0U;
    const abi_status_t status =
        EncodeExeImage(request->exe_header, request->payload, request->payload_size,
                       request->out_data, request->out_capacity, &written);
    if (status != ABI_STATUS_OK)
    {
        return status;
    }
    *result = formats_exe_encode_result_t{};
    result->header.abi_version = FORMATS_EXE_API_VERSION;
    result->header.struct_size = static_cast<std::uint32_t>(sizeof(*result));
    result->bytes_written = written;
    return ABI_STATUS_OK;
}

abi_status_t ResolveRamSliceImpl(const formats_exe_slice_request_t* request,
                                 formats_exe_slice_result_t* result) noexcept
{
    if (result == nullptr || request == nullptr ||
        !RequestValid(&request->header, sizeof(*request)))
    {
        return ABI_STATUS_INVALID_ARGUMENT;
    }
    std::size_t file_offset = 0U;
    const abi_status_t status = ResolveSlice(request->data, request->data_size,
                                             request->ram_address, request->length, &file_offset);
    if (status != ABI_STATUS_OK)
    {
        return status;
    }
    *result = formats_exe_slice_result_t{};
    result->header.abi_version = FORMATS_EXE_API_VERSION;
    result->header.struct_size = static_cast<std::uint32_t>(sizeof(*result));
    result->file_offset = file_offset;
    result->length = request->length;
    return ABI_STATUS_OK;
}

abi_status_t ReadRamWordImpl(const formats_exe_slice_request_t* request,
                             formats_exe_slice_result_t* result) noexcept
{
    if (result == nullptr || request == nullptr ||
        !RequestValid(&request->header, sizeof(*request)))
    {
        return ABI_STATUS_INVALID_ARGUMENT;
    }
    std::size_t file_offset = 0U;
    const abi_status_t status =
        ResolveSlice(request->data, request->data_size, request->ram_address, kWordBytes,
                     &file_offset);
    if (status != ABI_STATUS_OK)
    {
        return status;
    }
    *result = formats_exe_slice_result_t{};
    result->header.abi_version = FORMATS_EXE_API_VERSION;
    result->header.struct_size = static_cast<std::uint32_t>(sizeof(*result));
    result->file_offset = file_offset;
    result->length = kWordBytes;
    result->word_value = ReadLe32(request->data + file_offset);
    return ABI_STATUS_OK;
}

abi_status_t EncodeOverlayImpl(const formats_exe_overlay_encode_request_t* request,
                               formats_exe_encode_result_t* result) noexcept
{
    if (result == nullptr || request == nullptr || request->overlay == nullptr ||
        !RequestValid(&request->header, sizeof(*request)) ||
        !RequestValid(&request->overlay->header, sizeof(*request->overlay)))
    {
        return ABI_STATUS_INVALID_ARGUMENT;
    }
    std::size_t written = 0U;
    const abi_status_t status =
        EncodeOverlayHeader(request->overlay, request->out_data, request->out_capacity, &written);
    if (status != ABI_STATUS_OK)
    {
        return status;
    }
    *result = formats_exe_encode_result_t{};
    result->header.abi_version = FORMATS_EXE_API_VERSION;
    result->header.struct_size = static_cast<std::uint32_t>(sizeof(*result));
    result->bytes_written = written;
    return ABI_STATUS_OK;
}

abi_status_t DecodeOverlayImpl(const formats_exe_buffer_request_t* request,
                               formats_exe_overlay_header_t* result) noexcept
{
    if (result == nullptr || request == nullptr ||
        !RequestValid(&request->header, sizeof(*request)))
    {
        return ABI_STATUS_INVALID_ARGUMENT;
    }
    return ParseOverlayHeader(request->data, request->data_size, result);
}

abi_status_t ValidateOverlayImpl(const formats_exe_buffer_request_t* request,
                                 formats_exe_validate_result_t* result) noexcept
{
    if (result == nullptr || request == nullptr ||
        !RequestValid(&request->header, sizeof(*request)))
    {
        return ABI_STATUS_INVALID_ARGUMENT;
    }
    *result = formats_exe_validate_result_t{};
    result->header.abi_version = FORMATS_EXE_API_VERSION;
    result->header.struct_size = static_cast<std::uint32_t>(sizeof(*result));
    formats_exe_overlay_header_t parsed{};
    if (ParseOverlayHeader(request->data, request->data_size, &parsed) == ABI_STATUS_OK)
    {
        result->valid = 1U;
        result->payload_offset = FORMATS_EXE_OVERLAY_HEADER_BYTES;
        result->payload_size = parsed.text_size;
    }
    return ABI_STATUS_OK;
}

constexpr formats_exe_api_t kApi = {
    .header = {.abi_version = FORMATS_EXE_API_VERSION,
               .struct_size = static_cast<std::uint32_t>(sizeof(formats_exe_api_t))},
    .validate_image = &ValidateImageImpl,
    .decode_header = &DecodeHeaderImpl,
    .encode_image = &EncodeImageImpl,
    .resolve_ram_slice = &ResolveRamSliceImpl,
    .read_ram_word = &ReadRamWordImpl,
    .encode_overlay_header = &EncodeOverlayImpl,
    .decode_overlay_header = &DecodeOverlayImpl,
    .validate_overlay = &ValidateOverlayImpl,
};
} // namespace

extern "C" FORMATS_EXE_PUBLIC const formats_exe_api_t* formats_exe_api(void)
{
    return &kApi;
}
