#pragma once

/* Text format leaf ABI. All boundary records start with abi_header_t. Provides
 * lossless BoF3 message, name and ASCII encoding/decoding with {TAG} and
 * {RAW:xx} markers, fixed-width name helpers, and string table offset lookup. */

#include <core/abi.h>

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C"
{
#endif

#define FORMATS_TEXT_API_VERSION ABI_MAKE_VERSION(1, 0, 0)
#define FORMATS_TEXT_ENCODING_MESSAGE 0U
#define FORMATS_TEXT_ENCODING_NAME 1U
#define FORMATS_TEXT_ENCODING_ASCII 2U
#define FORMATS_TEXT_TABLE_OFFSET_U16 2U
#define FORMATS_TEXT_TABLE_OFFSET_U32 4U
#define FORMATS_TEXT_TERMINATOR_BYTE 0x00U

#if defined(_WIN32)
#define FORMATS_TEXT_PUBLIC
#elif defined(__GNUC__) || defined(__clang__)
#define FORMATS_TEXT_PUBLIC __attribute__((visibility("default")))
#else
#define FORMATS_TEXT_PUBLIC
#endif

typedef struct formats_text_decode_request
{
    abi_header_t header;
    uint32_t encoding;
    uint32_t reserved;
    const uint8_t* raw;
    size_t raw_size;
    char* out_utf8;
    size_t out_capacity;
} formats_text_decode_request_t;

typedef struct formats_text_decode_result
{
    abi_header_t header;
    size_t bytes_written;
} formats_text_decode_result_t;

typedef struct formats_text_encode_request
{
    abi_header_t header;
    uint32_t encoding;
    uint32_t reserved;
    const char* utf8;
    size_t utf8_size;
    uint8_t* out_raw;
    size_t out_capacity;
} formats_text_encode_request_t;

typedef struct formats_text_encode_result
{
    abi_header_t header;
    size_t bytes_written;
} formats_text_encode_result_t;

typedef struct formats_text_name_field_request
{
    abi_header_t header;
    const char* utf8;
    size_t utf8_size;
    uint8_t* out_field;
    size_t field_width;
} formats_text_name_field_request_t;

typedef struct formats_text_name_decode_request
{
    abi_header_t header;
    const uint8_t* field;
    size_t field_width;
    char* out_utf8;
    size_t out_capacity;
} formats_text_name_decode_request_t;

typedef struct formats_text_table_lookup_request
{
    abi_header_t header;
    const uint8_t* table_data;
    size_t table_size;
    uint32_t entry_count;
    uint32_t entry_index;
    uint32_t offset_width;
    uint32_t stop_at_zero;
} formats_text_table_lookup_request_t;

typedef struct formats_text_table_lookup_result
{
    abi_header_t header;
    size_t offset;
    size_t length;
} formats_text_table_lookup_result_t;

typedef struct formats_text_api_table
{
    abi_header_t header;
    abi_status_t (*decode)(const formats_text_decode_request_t* request,
                           formats_text_decode_result_t* result);
    abi_status_t (*encode)(const formats_text_encode_request_t* request,
                           formats_text_encode_result_t* result);
    abi_status_t (*decode_name_field)(const formats_text_name_decode_request_t* request,
                                      formats_text_decode_result_t* result);
    abi_status_t (*encode_name_field)(const formats_text_name_field_request_t* request,
                                      formats_text_encode_result_t* result);
    abi_status_t (*lookup_table_entry)(const formats_text_table_lookup_request_t* request,
                                       formats_text_table_lookup_result_t* result);
} formats_text_api_t;

FORMATS_TEXT_PUBLIC const formats_text_api_t* formats_text_api(void);

#ifdef __cplusplus
}
#endif
