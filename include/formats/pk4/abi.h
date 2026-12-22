#pragma once

/* PK4 mod archive, pack.toml schema v2 validator, Save Schema v2 binary
 * envelope, and FIPS 180-4 SHA-256 leaf ABI. All boundary records start with
 * abi_header_t; callers own every input and output buffer. */

#include <core/abi.h>

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C"
{
#endif

#define FORMATS_PK4_API_VERSION ABI_MAKE_VERSION(1, 0, 0)
#define FORMATS_PK4_MODULE_ID 0x100DU

#define FORMATS_PK4_SHA256_BYTES 32U
#define FORMATS_PK4_MAX_ARCHIVE_BYTES (256U * 1024U * 1024U)
#define FORMATS_PK4_MAX_ENTRIES 4096U
#define FORMATS_PK4_MAX_PATH_BYTES 255U
#define FORMATS_PK4_MAX_ID_BYTES 64U
#define FORMATS_PK4_MAX_NAME_BYTES 128U
#define FORMATS_PK4_MAX_META_BYTES 64U

/* Fixed DOS timestamp for deterministic builds: 1980-01-01 00:00:00. */
#define FORMATS_PK4_DOS_TIME_FIXED 0x0000U
#define FORMATS_PK4_DOS_DATE_FIXED 0x0021U

/* pack.toml schema v2 contract. */
#define FORMATS_PK4_MANIFEST_SCHEMA_V2 2U

/* Save Schema v2 binary envelope contract (48-byte fixed header + payload). */
#define FORMATS_PK4_SAVE_V2_MAGIC 0x32533342U
#define FORMATS_PK4_SAVE_V2_VERSION 2U
#define FORMATS_PK4_SAVE_V2_HEADER_BYTES 48U
#define FORMATS_PK4_SAVE_FLAG_COMPRESSED 0x01U
#define FORMATS_PK4_SAVE_FLAG_ENCRYPTED 0x02U
#define FORMATS_PK4_SAVE_KNOWN_FLAGS_MASK 0x03U

#if defined(_WIN32)
#define FORMATS_PK4_PUBLIC
#elif defined(__GNUC__) || defined(__clang__)
#define FORMATS_PK4_PUBLIC __attribute__((visibility("default")))
#else
#define FORMATS_PK4_PUBLIC
#endif

typedef struct formats_pk4_sha256_request
{
    abi_header_t header;
    const uint8_t* data;
    size_t data_size;
} formats_pk4_sha256_request_t;

typedef struct formats_pk4_sha256_result
{
    abi_header_t header;
    uint8_t digest[FORMATS_PK4_SHA256_BYTES];
} formats_pk4_sha256_result_t;

typedef struct formats_pk4_input_entry
{
    const char* path;
    size_t path_size;
    const uint8_t* data;
    size_t data_size;
} formats_pk4_input_entry_t;

typedef struct formats_pk4_build_request
{
    abi_header_t header;
    const formats_pk4_input_entry_t* entries;
    size_t entry_count;
    uint8_t* out_archive;
    size_t out_capacity;
} formats_pk4_build_request_t;

typedef struct formats_pk4_build_result
{
    abi_header_t header;
    size_t bytes_written;
    size_t required_bytes;
} formats_pk4_build_result_t;

typedef struct formats_pk4_entry_info
{
    uint32_t data_offset;
    uint32_t data_size;
    uint32_t crc32;
    uint32_t path_length;
    char path[FORMATS_PK4_MAX_PATH_BYTES + 1U];
} formats_pk4_entry_info_t;

typedef struct formats_pk4_index_request
{
    abi_header_t header;
    const uint8_t* archive;
    size_t archive_size;
    formats_pk4_entry_info_t* out_entries;
    size_t out_entry_capacity;
} formats_pk4_index_request_t;

typedef struct formats_pk4_index_result
{
    abi_header_t header;
    size_t entry_count;
    size_t total_entries;
} formats_pk4_index_result_t;

typedef struct formats_pk4_extract_request
{
    abi_header_t header;
    const uint8_t* archive;
    size_t archive_size;
    const char* path;
    size_t path_size;
    uint8_t* out_data;
    size_t out_capacity;
} formats_pk4_extract_request_t;

typedef struct formats_pk4_extract_result
{
    abi_header_t header;
    size_t bytes_written;
    size_t required_bytes;
} formats_pk4_extract_result_t;

typedef struct formats_pk4_manifest_request
{
    abi_header_t header;
    const char* toml_text;
    size_t toml_size;
} formats_pk4_manifest_request_t;

typedef struct formats_pk4_manifest_result
{
    abi_header_t header;
    uint32_t schema;
    uint32_t has_version;
    uint32_t has_category;
    uint32_t has_min_engine_version;
    char id[FORMATS_PK4_MAX_ID_BYTES + 1U];
    char name[FORMATS_PK4_MAX_NAME_BYTES + 1U];
    char version[FORMATS_PK4_MAX_META_BYTES + 1U];
    char category[FORMATS_PK4_MAX_META_BYTES + 1U];
    char min_engine_version[FORMATS_PK4_MAX_META_BYTES + 1U];
} formats_pk4_manifest_result_t;

typedef struct formats_pk4_save_encode_request
{
    abi_header_t header;
    uint32_t flags;
    uint32_t reserved;
    const uint8_t* payload;
    size_t payload_size;
    uint8_t* out_envelope;
    size_t out_capacity;
} formats_pk4_save_encode_request_t;

typedef struct formats_pk4_save_encode_result
{
    abi_header_t header;
    size_t bytes_written;
    size_t required_bytes;
    uint8_t sha256[FORMATS_PK4_SHA256_BYTES];
} formats_pk4_save_encode_result_t;

typedef struct formats_pk4_save_verify_request
{
    abi_header_t header;
    const uint8_t* envelope;
    size_t envelope_size;
} formats_pk4_save_verify_request_t;

typedef struct formats_pk4_save_verify_result
{
    abi_header_t header;
    uint32_t valid;
    uint32_t version;
    uint32_t flags;
    uint32_t payload_length;
    uint8_t sha256[FORMATS_PK4_SHA256_BYTES];
} formats_pk4_save_verify_result_t;

typedef struct formats_pk4_save_decode_request
{
    abi_header_t header;
    const uint8_t* envelope;
    size_t envelope_size;
    uint8_t* out_payload;
    size_t out_capacity;
} formats_pk4_save_decode_request_t;

typedef struct formats_pk4_save_decode_result
{
    abi_header_t header;
    uint32_t flags;
    uint32_t reserved;
    size_t bytes_written;
    size_t required_bytes;
    uint8_t sha256[FORMATS_PK4_SHA256_BYTES];
} formats_pk4_save_decode_result_t;

typedef struct formats_pk4_api_table
{
    abi_header_t header;
    abi_status_t (*sha256)(const formats_pk4_sha256_request_t* request,
                           formats_pk4_sha256_result_t* result);
    abi_status_t (*build_archive)(const formats_pk4_build_request_t* request,
                                  formats_pk4_build_result_t* result);
    abi_status_t (*index_archive)(const formats_pk4_index_request_t* request,
                                  formats_pk4_index_result_t* result);
    abi_status_t (*extract_entry)(const formats_pk4_extract_request_t* request,
                                  formats_pk4_extract_result_t* result);
    abi_status_t (*validate_manifest_v2)(const formats_pk4_manifest_request_t* request,
                                         formats_pk4_manifest_result_t* result);
    abi_status_t (*encode_save_v2)(const formats_pk4_save_encode_request_t* request,
                                   formats_pk4_save_encode_result_t* result);
    abi_status_t (*verify_save_v2)(const formats_pk4_save_verify_request_t* request,
                                   formats_pk4_save_verify_result_t* result);
    abi_status_t (*decode_save_v2)(const formats_pk4_save_decode_request_t* request,
                                   formats_pk4_save_decode_result_t* result);
} formats_pk4_api_t;

FORMATS_PK4_PUBLIC const formats_pk4_api_t* formats_pk4_api(void);

#ifdef __cplusplus
}
#endif
