#pragma once

/* EMI and VEMI archive format leaf ABI. All boundary records start with
 * abi_header_t. The implementation is a pure C++23 translation unit behind a
 * C11-compatible function table; callers own every input/output buffer. */

#include <core/abi.h>

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C"
{
#endif

#define FORMATS_EMI_API_VERSION ABI_MAKE_VERSION(1, 0, 0)
#define FORMATS_EMI_HEADER_BYTES 16u
#define FORMATS_EMI_TOC_ENTRY_BYTES 16u
#define FORMATS_EMI_SECTOR_BYTES 2048u
#define FORMATS_EMI_MAGIC_BYTES 8u
#define FORMATS_EMI_MAX_TOC_ENTRIES ((FORMATS_EMI_SECTOR_BYTES - FORMATS_EMI_HEADER_BYTES) / FORMATS_EMI_TOC_ENTRY_BYTES)

#define FORMATS_EMI_KIND_EMI 0u
#define FORMATS_EMI_KIND_VEMI 1u

#define FORMATS_EMI_TYPE_LZ77 1u
#define FORMATS_EMI_TYPE_VRAM 3u
#define FORMATS_EMI_TYPE_VAB_HEADER 6u
#define FORMATS_EMI_TYPE_VAB_BODY 7u
#define FORMATS_EMI_TYPE_CUE 8u
#define FORMATS_EMI_TYPE_SEP 10u

#if defined(_WIN32)
#define FORMATS_EMI_PUBLIC
#elif defined(__GNUC__) || defined(__clang__)
#define FORMATS_EMI_PUBLIC __attribute__((visibility("default")))
#else
#define FORMATS_EMI_PUBLIC
#endif

typedef struct formats_emi_archive_view
{
    const uint8_t* data;
    size_t size;
} formats_emi_archive_view_t;

typedef struct formats_emi_inspect_request
{
    abi_header_t header;
    formats_emi_archive_view_t archive;
} formats_emi_inspect_request_t;

typedef struct formats_emi_inspect_result
{
    abi_header_t header;
    uint32_t kind;
    uint32_t version;
    uint32_t entry_count;
    uint32_t sector_bytes;
} formats_emi_inspect_result_t;

typedef struct formats_emi_entry_request
{
    abi_header_t header;
    formats_emi_archive_view_t archive;
    uint32_t index;
    uint32_t reserved;
} formats_emi_entry_request_t;

typedef struct formats_emi_find_request
{
    abi_header_t header;
    formats_emi_archive_view_t archive;
    uint16_t file_type;
    uint16_t reserved;
    uint32_t occurrence;
} formats_emi_find_request_t;

typedef struct formats_emi_entry_result
{
    abi_header_t header;
    uint32_t index;
    uint32_t size;
    uint64_t offset;
    uint32_t ram_ptr;
    uint32_t first4;
    uint16_t file_type;
    uint16_t reserved;
} formats_emi_entry_result_t;

typedef struct formats_emi_extract_request
{
    abi_header_t header;
    formats_emi_archive_view_t archive;
    uint32_t index;
    uint32_t reserved;
    uint8_t* out_data;
    size_t out_capacity;
} formats_emi_extract_request_t;

typedef struct formats_emi_extract_result
{
    abi_header_t header;
    size_t bytes_written;
    size_t bytes_needed;
} formats_emi_extract_result_t;

typedef struct formats_emi_validate_result
{
    abi_header_t header;
    uint32_t valid;
    uint32_t failing_entry;
} formats_emi_validate_result_t;

typedef struct formats_emi_pack_entry
{
    const uint8_t* data;
    size_t size;
    uint32_t ram_ptr;
    uint32_t first4;
    uint16_t file_type;
    uint16_t reserved;
} formats_emi_pack_entry_t;

typedef struct formats_emi_pack_request
{
    abi_header_t header;
    uint32_t kind;
    uint32_t version;
    const formats_emi_pack_entry_t* entries;
    size_t entry_count;
    uint8_t* out_data;
    size_t out_capacity;
} formats_emi_pack_request_t;

typedef struct formats_emi_pack_result
{
    abi_header_t header;
    size_t bytes_written;
    size_t bytes_needed;
} formats_emi_pack_result_t;

typedef struct formats_emi_api_table
{
    abi_header_t header;
    abi_status_t (*inspect)(const formats_emi_inspect_request_t* request,
                            formats_emi_inspect_result_t* result);
    abi_status_t (*validate)(const formats_emi_inspect_request_t* request,
                             formats_emi_validate_result_t* result);
    abi_status_t (*read_entry)(const formats_emi_entry_request_t* request,
                               formats_emi_entry_result_t* result);
    abi_status_t (*find_by_type)(const formats_emi_find_request_t* request,
                                 formats_emi_entry_result_t* result);
    abi_status_t (*extract_entry)(const formats_emi_extract_request_t* request,
                                  formats_emi_extract_result_t* result);
    abi_status_t (*pack)(const formats_emi_pack_request_t* request,
                         formats_emi_pack_result_t* result);
} formats_emi_api_t;

FORMATS_EMI_PUBLIC const formats_emi_api_t* formats_emi_api(void);

#ifdef __cplusplus
}
#endif
