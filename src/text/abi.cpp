#include "text_internal.hpp"

#include <cstring>

namespace
{
using namespace formats::text::internal;

constexpr std::size_t kByteShift8 = 8U;
constexpr std::size_t kByteShift16 = 16U;
constexpr std::size_t kByteShift24 = 24U;

std::uint32_t read_offset(const std::uint8_t* data, std::size_t offset, std::uint32_t width) noexcept
{
    const std::uint8_t* p = data + offset;
    if (width == FORMATS_TEXT_TABLE_OFFSET_U16)
    {
        return static_cast<std::uint32_t>(p[0]) | (static_cast<std::uint32_t>(p[1]) << kByteShift8);
    }
    return static_cast<std::uint32_t>(p[0]) | (static_cast<std::uint32_t>(p[1]) << kByteShift8) |
           (static_cast<std::uint32_t>(p[2]) << kByteShift16) |
           (static_cast<std::uint32_t>(p[3]) << kByteShift24);
}

abi_status_t DecodeImpl(const formats_text_decode_request_t* request,
                        formats_text_decode_result_t* result) noexcept
{
    if (request == nullptr || result == nullptr || !header_ok(&request->header, sizeof(*request)) ||
        !valid_encoding(request->encoding) || (request->raw_size > 0U && request->raw == nullptr))
    {
        return ABI_STATUS_INVALID_ARGUMENT;
    }
    *result = formats_text_decode_result_t{};
    stamp_header(&result->header, sizeof(*result));
    return decode_bytes(request->encoding, request->raw, request->raw_size, request->out_utf8,
                        request->out_capacity, &result->bytes_written);
}

abi_status_t EncodeImpl(const formats_text_encode_request_t* request,
                        formats_text_encode_result_t* result) noexcept
{
    if (request == nullptr || result == nullptr || !header_ok(&request->header, sizeof(*request)) ||
        !valid_encoding(request->encoding) || (request->utf8_size > 0U && request->utf8 == nullptr))
    {
        return ABI_STATUS_INVALID_ARGUMENT;
    }
    *result = formats_text_encode_result_t{};
    stamp_header(&result->header, sizeof(*result));
    return encode_utf8(request->encoding, request->utf8, request->utf8_size, request->out_raw,
                       request->out_capacity, &result->bytes_written);
}

abi_status_t DecodeNameFieldImpl(const formats_text_name_decode_request_t* request,
                                 formats_text_decode_result_t* result) noexcept
{
    if (request == nullptr || result == nullptr || !header_ok(&request->header, sizeof(*request)) ||
        (request->field_width > 0U && request->field == nullptr))
    {
        return ABI_STATUS_INVALID_ARGUMENT;
    }
    std::size_t trimmed = request->field_width;
    while (trimmed > 0U && request->field[trimmed - 1U] == FORMATS_TEXT_TERMINATOR_BYTE)
    {
        --trimmed;
    }
    *result = formats_text_decode_result_t{};
    stamp_header(&result->header, sizeof(*result));
    return decode_bytes(FORMATS_TEXT_ENCODING_NAME, request->field, trimmed, request->out_utf8,
                        request->out_capacity, &result->bytes_written);
}

abi_status_t EncodeNameFieldImpl(const formats_text_name_field_request_t* request,
                                 formats_text_encode_result_t* result) noexcept
{
    if (request == nullptr || result == nullptr || !header_ok(&request->header, sizeof(*request)) ||
        (request->utf8_size > 0U && request->utf8 == nullptr) ||
        (request->field_width > 0U && request->out_field == nullptr))
    {
        return ABI_STATUS_INVALID_ARGUMENT;
    }
    *result = formats_text_encode_result_t{};
    stamp_header(&result->header, sizeof(*result));
    if (request->field_width > 0U)
    {
        std::memset(request->out_field, 0, request->field_width);
    }
    std::size_t encoded_len = 0U;
    const abi_status_t status =
        encode_utf8(FORMATS_TEXT_ENCODING_NAME, request->utf8, request->utf8_size,
                    request->out_field, request->field_width, &encoded_len);
    result->bytes_written = encoded_len;
    if (status == ABI_STATUS_BUFFER_TOO_SMALL)
    {
        return ABI_STATUS_BUFFER_TOO_SMALL;
    }
    return status;
}

abi_status_t LookupTableEntryImpl(const formats_text_table_lookup_request_t* request,
                                  formats_text_table_lookup_result_t* result) noexcept
{
    if (request == nullptr || result == nullptr || !header_ok(&request->header, sizeof(*request)) ||
        request->table_data == nullptr ||
        (request->offset_width != FORMATS_TEXT_TABLE_OFFSET_U16 &&
         request->offset_width != FORMATS_TEXT_TABLE_OFFSET_U32))
    {
        return ABI_STATUS_INVALID_ARGUMENT;
    }
    if (request->entry_index >= request->entry_count)
    {
        return ABI_STATUS_NOT_FOUND;
    }
    const std::size_t table_bytes =
        static_cast<std::size_t>(request->entry_count) * static_cast<std::size_t>(request->offset_width);
    if (table_bytes > request->table_size)
    {
        return ABI_STATUS_CORRUPT_DATA;
    }
    const std::size_t start = read_offset(
        request->table_data,
        static_cast<std::size_t>(request->entry_index) * static_cast<std::size_t>(request->offset_width),
        request->offset_width);
    if (start > request->table_size)
    {
        return ABI_STATUS_CORRUPT_DATA;
    }
    std::size_t end = request->table_size;
    if ((request->entry_index + 1U) < request->entry_count)
    {
        const std::size_t next = read_offset(
            request->table_data,
            static_cast<std::size_t>(request->entry_index + 1U) *
                static_cast<std::size_t>(request->offset_width),
            request->offset_width);
        if (next >= start && next <= request->table_size)
        {
            end = next;
        }
    }
    if (request->stop_at_zero != 0U)
    {
        for (std::size_t i = start; i < end; ++i)
        {
            if (request->table_data[i] == FORMATS_TEXT_TERMINATOR_BYTE)
            {
                end = i;
                break;
            }
        }
    }
    *result = formats_text_table_lookup_result_t{};
    stamp_header(&result->header, sizeof(*result));
    result->offset = start;
    result->length = end - start;
    return ABI_STATUS_OK;
}

constexpr formats_text_api_t kApi = {
    .header = {.abi_version = FORMATS_TEXT_API_VERSION,
               .struct_size = static_cast<std::uint32_t>(sizeof(formats_text_api_t))},
    .decode = &DecodeImpl,
    .encode = &EncodeImpl,
    .decode_name_field = &DecodeNameFieldImpl,
    .encode_name_field = &EncodeNameFieldImpl,
    .lookup_table_entry = &LookupTableEntryImpl,
};
} // namespace

extern "C" FORMATS_TEXT_PUBLIC const formats_text_api_t* formats_text_api(void)
{
    return &kApi;
}
