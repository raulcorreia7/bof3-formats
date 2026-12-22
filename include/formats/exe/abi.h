#pragma once

/* PS-X EXE and overlay header format leaf ABI. All boundary records start with
 * abi_header_t. The implementation is pure C++23 behind a C11-compatible
 * function table; callers own every input and output buffer. */

#include <core/abi.h>

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C"
{
#endif

#define FORMATS_EXE_API_VERSION ABI_MAKE_VERSION(1, 0, 0)
#define FORMATS_EXE_MAGIC_BYTES 8u
#define FORMATS_EXE_HEADER_BYTES 2048u
#define FORMATS_EXE_MARKER_OFFSET 0x4Cu
#define FORMATS_EXE_MARKER_CAPACITY 128u
#define FORMATS_EXE_OVERLAY_HEADER_BYTES 32u
#define FORMATS_EXE_OVERLAY_MAGIC 0x4F564C42u
#define FORMATS_EXE_OVERLAY_FORMAT_VERSION 1u
#define FORMATS_EXE_SCENARIO_MODULE_BASE 0x105u
#define FORMATS_EXE_SCENARIO_WINDOW_ADDR 0x801F6C00u
#define FORMATS_EXE_SCENARIO_WINDOW_BYTES 32384u

#if defined(_WIN32)
#define FORMATS_EXE_PUBLIC
#elif defined(__GNUC__) || defined(__clang__)
#define FORMATS_EXE_PUBLIC __attribute__((visibility("default")))
#else
#define FORMATS_EXE_PUBLIC
#endif

typedef struct formats_exe_header
{
    abi_header_t header;
    uint32_t initial_pc;
    uint32_t initial_gp;
    uint32_t load_address;
    uint32_t text_size;
    uint32_t data_address;
    uint32_t data_size;
    uint32_t bss_address;
    uint32_t bss_size;
    uint32_t sp_base;
    uint32_t sp_offset;
    uint32_t marker_length;
    char marker[FORMATS_EXE_MARKER_CAPACITY + 1u];
} formats_exe_header_t;

typedef struct formats_exe_overlay_header
{
    abi_header_t header;
    uint32_t magic;
    uint32_t format_version;
    uint32_t overlay_id;
    uint32_t load_address;
    uint32_t text_size;
    uint32_t bss_size;
    uint32_t entry_offset;
    uint32_t flags;
} formats_exe_overlay_header_t;

typedef struct formats_exe_buffer_request
{
    abi_header_t header;
    const uint8_t* data;
    size_t data_size;
} formats_exe_buffer_request_t;

typedef struct formats_exe_validate_result
{
    abi_header_t header;
    uint32_t valid;
    uint32_t payload_offset;
    uint32_t payload_size;
    uint32_t reserved;
} formats_exe_validate_result_t;

typedef struct formats_exe_encode_request
{
    abi_header_t header;
    const formats_exe_header_t* exe_header;
    const uint8_t* payload;
    size_t payload_size;
    uint8_t* out_data;
    size_t out_capacity;
} formats_exe_encode_request_t;

typedef struct formats_exe_encode_result
{
    abi_header_t header;
    size_t bytes_written;
} formats_exe_encode_result_t;

typedef struct formats_exe_slice_request
{
    abi_header_t header;
    const uint8_t* data;
    size_t data_size;
    uint32_t ram_address;
    size_t length;
} formats_exe_slice_request_t;

typedef struct formats_exe_slice_result
{
    abi_header_t header;
    size_t file_offset;
    size_t length;
    uint32_t word_value;
    uint32_t reserved;
} formats_exe_slice_result_t;

typedef struct formats_exe_overlay_encode_request
{
    abi_header_t header;
    const formats_exe_overlay_header_t* overlay;
    uint8_t* out_data;
    size_t out_capacity;
} formats_exe_overlay_encode_request_t;

typedef struct formats_exe_api_table
{
    abi_header_t header;
    abi_status_t (*validate_image)(const formats_exe_buffer_request_t* request,
                                   formats_exe_validate_result_t* result);
    abi_status_t (*decode_header)(const formats_exe_buffer_request_t* request,
                                  formats_exe_header_t* result);
    abi_status_t (*encode_image)(const formats_exe_encode_request_t* request,
                                 formats_exe_encode_result_t* result);
    abi_status_t (*resolve_ram_slice)(const formats_exe_slice_request_t* request,
                                      formats_exe_slice_result_t* result);
    abi_status_t (*read_ram_word)(const formats_exe_slice_request_t* request,
                                  formats_exe_slice_result_t* result);
    abi_status_t (*encode_overlay_header)(const formats_exe_overlay_encode_request_t* request,
                                          formats_exe_encode_result_t* result);
    abi_status_t (*decode_overlay_header)(const formats_exe_buffer_request_t* request,
                                          formats_exe_overlay_header_t* result);
    abi_status_t (*validate_overlay)(const formats_exe_buffer_request_t* request,
                                     formats_exe_validate_result_t* result);
} formats_exe_api_t;

/* Returns the static v1 function table. The host wires this pointer in its
 * composition root; there is no registry, service locator or dynamic lookup. */
FORMATS_EXE_PUBLIC const formats_exe_api_t* formats_exe_api(void);

#ifdef __cplusplus
}
#endif
