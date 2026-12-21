#pragma once

/* Memcard format leaf ABI. All boundary records start with abi_header_t. The
 * implementation is a pure C++23 translation unit behind a C11-compatible
 * function table; callers own every input/output buffer. */

#include <core/abi.h>

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C"
{
#endif

#define FORMATS_MEMCARD_API_VERSION ABI_MAKE_VERSION(1, 0, 0)
#define FORMATS_MEMCARD_CARD_BYTES (128u * 1024u)
#define FORMATS_MEMCARD_FRAME_BYTES 128u
#define FORMATS_MEMCARD_BLOCK_BYTES 8192u
#define FORMATS_MEMCARD_SLOT_COUNT 15u
#define FORMATS_MEMCARD_SLOT_NAME_BYTES 20u

#if defined(_WIN32)
#define FORMATS_MEMCARD_PUBLIC
#elif defined(__GNUC__) || defined(__clang__)
#define FORMATS_MEMCARD_PUBLIC __attribute__((visibility("default")))
#else
#define FORMATS_MEMCARD_PUBLIC
#endif

typedef struct formats_memcard_checksum_request
{
    abi_header_t header;
    const uint8_t* frame;
    size_t frame_size;
} formats_memcard_checksum_request_t;

typedef struct formats_memcard_checksum_result
{
    abi_header_t header;
    uint8_t checksum;
    uint8_t reserved[3];
} formats_memcard_checksum_result_t;

typedef struct formats_memcard_format_request
{
    abi_header_t header;
    uint8_t* card;
    size_t card_size;
} formats_memcard_format_request_t;

typedef struct formats_memcard_validate_request
{
    abi_header_t header;
    const uint8_t* card;
    size_t card_size;
} formats_memcard_validate_request_t;

typedef struct formats_memcard_validate_result
{
    abi_header_t header;
    uint32_t valid;
    uint32_t reserved;
} formats_memcard_validate_result_t;

typedef struct formats_memcard_slot_request
{
    abi_header_t header;
    const uint8_t* card;
    size_t card_size;
    uint32_t slot;
} formats_memcard_slot_request_t;

typedef struct formats_memcard_slot_result
{
    abi_header_t header;
    uint32_t occupied;
    uint32_t writable_single_block;
    uint32_t name_length;
    char filename[FORMATS_MEMCARD_SLOT_NAME_BYTES + 1u];
} formats_memcard_slot_result_t;

typedef struct formats_memcard_write_slot_request
{
    abi_header_t header;
    uint8_t* card;
    size_t card_size;
    uint32_t slot;
    const char* filename;
    size_t filename_size;
} formats_memcard_write_slot_request_t;

typedef struct formats_memcard_api_table
{
    abi_header_t header;
    abi_status_t (*frame_checksum)(const formats_memcard_checksum_request_t* request,
                                   formats_memcard_checksum_result_t* result);
    abi_status_t (*format_blank)(const formats_memcard_format_request_t* request);
    abi_status_t (*validate_image)(const formats_memcard_validate_request_t* request,
                                   formats_memcard_validate_result_t* result);
    abi_status_t (*read_slot)(const formats_memcard_slot_request_t* request,
                              formats_memcard_slot_result_t* result);
    abi_status_t (*write_slot_entry)(const formats_memcard_write_slot_request_t* request);
} formats_memcard_api_t;

/* Returns the static v1 function table. The host wires this pointer in its
 * composition root; there is no registry, service locator or dynamic lookup. */
FORMATS_MEMCARD_PUBLIC const formats_memcard_api_t* formats_memcard_api(void);

#ifdef __cplusplus
}
#endif
