#pragma once

/* PlayStation / BoF3 LZSS and type-1 LZ77 compression leaf ABI. All boundary
 * records start with abi_header_t. Callers own every input/output buffer. */

#include <core/abi.h>

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C"
{
#endif

#define FORMATS_LZSS_API_VERSION ABI_MAKE_VERSION(1, 0, 0)
#define FORMATS_LZSS_RING_BYTES 512u
#define FORMATS_LZSS_RING_START 494u
#define FORMATS_LZSS_MIN_MATCH_BYTES 3u
#define FORMATS_LZSS_MAX_MATCH_BYTES 18u

#define FORMATS_LZ77_HEADER_BYTES 6u
#define FORMATS_LZ77_WINDOW_BYTES 2048u
#define FORMATS_LZ77_HEADER_MARKER 0xFFFFu
#define FORMATS_LZ77_MIN_MATCH_BYTES 3u
#define FORMATS_LZ77_MAX_MATCH_BYTES 273u

#if defined(_WIN32)
#define FORMATS_LZSS_PUBLIC
#elif defined(__GNUC__) || defined(__clang__)
#define FORMATS_LZSS_PUBLIC __attribute__((visibility("default")))
#else
#define FORMATS_LZSS_PUBLIC
#endif

typedef struct formats_lzss_decode_request
{
    abi_header_t header;
    const uint8_t* input;
    size_t input_size;
    uint8_t* output;
    size_t output_size;
} formats_lzss_decode_request_t;

typedef struct formats_lzss_decode_result
{
    abi_header_t header;
    size_t bytes_written;
    size_t bytes_consumed;
} formats_lzss_decode_result_t;

typedef struct formats_lzss_encode_request
{
    abi_header_t header;
    const uint8_t* input;
    size_t input_size;
    uint8_t* output;
    size_t output_capacity;
} formats_lzss_encode_request_t;

typedef struct formats_lzss_encode_result
{
    abi_header_t header;
    size_t bytes_written;
    size_t bytes_needed;
} formats_lzss_encode_result_t;

typedef struct formats_lzss_peek_request
{
    abi_header_t header;
    const uint8_t* input;
    size_t input_size;
} formats_lzss_peek_request_t;

typedef struct formats_lzss_peek_result
{
    abi_header_t header;
    uint32_t decoded_size;
    uint16_t marker;
    uint16_t reserved;
} formats_lzss_peek_result_t;

typedef struct formats_lzss_api_table
{
    abi_header_t header;
    abi_status_t (*decompress_lzss)(const formats_lzss_decode_request_t* request,
                                    formats_lzss_decode_result_t* result);
    abi_status_t (*compress_lzss)(const formats_lzss_encode_request_t* request,
                                  formats_lzss_encode_result_t* result);
    abi_status_t (*peek_lz77_size)(const formats_lzss_peek_request_t* request,
                                   formats_lzss_peek_result_t* result);
    abi_status_t (*decompress_lz77)(const formats_lzss_decode_request_t* request,
                                    formats_lzss_decode_result_t* result);
    abi_status_t (*compress_lz77)(const formats_lzss_encode_request_t* request,
                                  formats_lzss_encode_result_t* result);
} formats_lzss_api_t;

FORMATS_LZSS_PUBLIC const formats_lzss_api_t* formats_lzss_api(void);

#ifdef __cplusplus
}
#endif
