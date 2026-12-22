#include "formats/lzss/abi.h"
#include "lz77.hpp"

#include <cstddef>
#include <cstdint>

namespace
{
bool RequestValid(const abi_header_t* header, std::size_t minimum_size) noexcept
{
    return abi_header_compatible(header, FORMATS_LZSS_API_VERSION,
                                 static_cast<std::uint32_t>(minimum_size)) != 0;
}

void InitResultHeader(abi_header_t* header, std::size_t size) noexcept
{
    header->abi_version = FORMATS_LZSS_API_VERSION;
    header->struct_size = static_cast<std::uint32_t>(size);
}

abi_status_t DecompressLzssImpl(const formats_lzss_decode_request_t* request,
                                formats_lzss_decode_result_t* result) noexcept
{
    if (request == nullptr || result == nullptr ||
        !RequestValid(&request->header, sizeof(*request)))
    {
        return ABI_STATUS_INVALID_ARGUMENT;
    }
    std::size_t written = 0U;
    std::size_t consumed = 0U;
    const abi_status_t status = formats::lzss::detail::DecompressLzss(
        request->input, request->input_size, request->output, request->output_size, &written,
        &consumed);
    if (status != ABI_STATUS_OK)
    {
        return status;
    }
    *result = formats_lzss_decode_result_t{};
    InitResultHeader(&result->header, sizeof(*result));
    result->bytes_written = written;
    result->bytes_consumed = consumed;
    return ABI_STATUS_OK;
}

abi_status_t CompressLzssImpl(const formats_lzss_encode_request_t* request,
                              formats_lzss_encode_result_t* result) noexcept
{
    if (request == nullptr || result == nullptr ||
        !RequestValid(&request->header, sizeof(*request)))
    {
        return ABI_STATUS_INVALID_ARGUMENT;
    }
    std::size_t written = 0U;
    std::size_t needed = 0U;
    const abi_status_t status = formats::lzss::detail::CompressLzss(
        request->input, request->input_size, request->output, request->output_capacity, &written,
        &needed);
    *result = formats_lzss_encode_result_t{};
    InitResultHeader(&result->header, sizeof(*result));
    result->bytes_written = written;
    result->bytes_needed = needed;
    return status;
}

abi_status_t PeekLz77SizeImpl(const formats_lzss_peek_request_t* request,
                              formats_lzss_peek_result_t* result) noexcept
{
    if (request == nullptr || result == nullptr ||
        !RequestValid(&request->header, sizeof(*request)))
    {
        return ABI_STATUS_INVALID_ARGUMENT;
    }
    std::uint32_t decoded_size = 0U;
    std::uint16_t marker = 0U;
    const abi_status_t status = formats::lzss::detail::PeekLz77Size(
        request->input, request->input_size, &decoded_size, &marker);
    if (status != ABI_STATUS_OK)
    {
        return status;
    }
    *result = formats_lzss_peek_result_t{};
    InitResultHeader(&result->header, sizeof(*result));
    result->decoded_size = decoded_size;
    result->marker = marker;
    return ABI_STATUS_OK;
}

abi_status_t DecompressLz77Impl(const formats_lzss_decode_request_t* request,
                                formats_lzss_decode_result_t* result) noexcept
{
    if (request == nullptr || result == nullptr ||
        !RequestValid(&request->header, sizeof(*request)))
    {
        return ABI_STATUS_INVALID_ARGUMENT;
    }
    std::size_t written = 0U;
    std::size_t consumed = 0U;
    const abi_status_t status = formats::lzss::detail::DecompressLz77(
        request->input, request->input_size, request->output, request->output_size, &written,
        &consumed);
    if (status != ABI_STATUS_OK)
    {
        return status;
    }
    *result = formats_lzss_decode_result_t{};
    InitResultHeader(&result->header, sizeof(*result));
    result->bytes_written = written;
    result->bytes_consumed = consumed;
    return ABI_STATUS_OK;
}

abi_status_t CompressLz77Impl(const formats_lzss_encode_request_t* request,
                              formats_lzss_encode_result_t* result) noexcept
{
    if (request == nullptr || result == nullptr ||
        !RequestValid(&request->header, sizeof(*request)))
    {
        return ABI_STATUS_INVALID_ARGUMENT;
    }
    std::size_t written = 0U;
    std::size_t needed = 0U;
    const abi_status_t status = formats::lzss::detail::CompressLz77(
        request->input, request->input_size, request->output, request->output_capacity, &written,
        &needed);
    *result = formats_lzss_encode_result_t{};
    InitResultHeader(&result->header, sizeof(*result));
    result->bytes_needed = needed;
    result->bytes_written = written;
    return status;
}

constexpr formats_lzss_api_t kApi = {
    .header = {.abi_version = FORMATS_LZSS_API_VERSION,
               .struct_size = static_cast<std::uint32_t>(sizeof(formats_lzss_api_t))},
    .decompress_lzss = &DecompressLzssImpl,
    .compress_lzss = &CompressLzssImpl,
    .peek_lz77_size = &PeekLz77SizeImpl,
    .decompress_lz77 = &DecompressLz77Impl,
    .compress_lz77 = &CompressLz77Impl,
};
} // namespace

extern "C" FORMATS_LZSS_PUBLIC const formats_lzss_api_t* formats_lzss_api(void)
{
    return &kApi;
}
