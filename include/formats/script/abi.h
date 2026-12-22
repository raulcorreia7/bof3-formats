#pragma once

/* Scenario and event script format leaf ABI. All boundary records start with
 * abi_header_t. The implementation is pure C++23 behind a C11-compatible
 * function table; callers own every input and output buffer. */

#include <core/abi.h>

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C"
{
#endif

#define FORMATS_SCRIPT_API_VERSION ABI_MAKE_VERSION(1, 0, 0)
#define FORMATS_SCRIPT_DIR_WORD_BYTES 4u
#define FORMATS_SCRIPT_TABLE_WORD_BYTES 2u
#define FORMATS_SCRIPT_STREAM_MAGIC 0x53464F42u
#define FORMATS_SCRIPT_STREAM_VERSION 1u
#define FORMATS_SCRIPT_STREAM_HEADER_BYTES 16u
#define FORMATS_SCRIPT_JUMP_ENTRY_BYTES 2u
#define FORMATS_SCRIPT_SCENARIO_COUNT 20u
#define FORMATS_SCRIPT_EVENT_SLOT_COUNT 64u
#define FORMATS_SCRIPT_OBJECT_SLOT_COUNT 66u
#define FORMATS_SCRIPT_FLAG_ROW_BYTES 8u
#define FORMATS_SCRIPT_EVENT_FLAG_BYTES 40u

#define FORMATS_SCRIPT_OP_NOP 0x00u
#define FORMATS_SCRIPT_OP_END 0x01u
#define FORMATS_SCRIPT_OP_WAIT 0x02u
#define FORMATS_SCRIPT_OP_SET_FLAG 0x03u
#define FORMATS_SCRIPT_OP_CLEAR_FLAG 0x04u
#define FORMATS_SCRIPT_OP_SHOW_MSG 0x05u
#define FORMATS_SCRIPT_OP_JUMP 0x06u
#define FORMATS_SCRIPT_OP_JUMP_IF_FLAG 0x07u
#define FORMATS_SCRIPT_OP_CALL_EVENT 0x08u
#define FORMATS_SCRIPT_OP_SET_MODE 0x09u
#define FORMATS_SCRIPT_OP_ADVANCE_CHAPTER 0x0Au
#define FORMATS_SCRIPT_OP_JUMP_TABLE 0x0Bu

#if defined(_WIN32)
#define FORMATS_SCRIPT_PUBLIC
#elif defined(__GNUC__) || defined(__clang__)
#define FORMATS_SCRIPT_PUBLIC __attribute__((visibility("default")))
#else
#define FORMATS_SCRIPT_PUBLIC
#endif

typedef struct formats_script_buffer_request
{
    abi_header_t header;
    const uint8_t* data;
    size_t data_size;
} formats_script_buffer_request_t;

typedef struct formats_script_table_info
{
    abi_header_t header;
    uint32_t valid;
    uint32_t dir_bytes;
    uint32_t section_count;
    uint32_t total_slot_count;
    uint32_t total_record_count;
    uint32_t reserved;
} formats_script_table_info_t;

typedef struct formats_script_record_request
{
    abi_header_t header;
    const uint8_t* data;
    size_t data_size;
    uint32_t section_index;
    uint32_t slot_index;
} formats_script_record_request_t;

typedef struct formats_script_record_result
{
    abi_header_t header;
    size_t file_offset;
    size_t byte_length;
} formats_script_record_result_t;

typedef struct formats_script_stream_header
{
    abi_header_t header;
    uint32_t magic;
    uint16_t format_version;
    uint16_t flags;
    uint16_t jump_count;
    uint16_t code_offset;
    uint32_t code_size;
} formats_script_stream_header_t;

typedef struct formats_script_encode_request
{
    abi_header_t header;
    uint16_t flags;
    uint16_t reserved;
    const uint16_t* jump_targets;
    size_t jump_count;
    const uint8_t* code;
    size_t code_size;
    uint8_t* out_data;
    size_t out_capacity;
} formats_script_encode_request_t;

typedef struct formats_script_encode_result
{
    abi_header_t header;
    size_t bytes_written;
} formats_script_encode_result_t;

typedef struct formats_script_jumps_request
{
    abi_header_t header;
    const uint8_t* data;
    size_t data_size;
    uint16_t* out_targets;
    size_t target_capacity;
} formats_script_jumps_request_t;

typedef struct formats_script_jumps_result
{
    abi_header_t header;
    size_t targets_written;
} formats_script_jumps_result_t;

typedef struct formats_script_step_request
{
    abi_header_t header;
    const uint8_t* data;
    size_t data_size;
    uint32_t cursor;
} formats_script_step_request_t;

typedef struct formats_script_step_result
{
    abi_header_t header;
    uint8_t opcode;
    uint8_t operand_size;
    uint8_t is_end;
    uint8_t is_jump;
    uint32_t instruction_offset;
    uint32_t next_cursor;
    uint32_t target_offset;
} formats_script_step_result_t;

typedef struct formats_script_validate_result
{
    abi_header_t header;
    uint32_t valid;
    uint32_t terminated_by_end;
    uint32_t instruction_count;
    uint32_t jump_instruction_count;
    uint32_t error_offset;
    uint32_t error_status;
} formats_script_validate_result_t;

typedef struct formats_script_api_table
{
    abi_header_t header;
    abi_status_t (*parse_table)(const formats_script_buffer_request_t* request,
                                formats_script_table_info_t* result);
    abi_status_t (*lookup_record)(const formats_script_record_request_t* request,
                                  formats_script_record_result_t* result);
    abi_status_t (*encode_stream)(const formats_script_encode_request_t* request,
                                  formats_script_encode_result_t* result);
    abi_status_t (*parse_stream_header)(const formats_script_buffer_request_t* request,
                                        formats_script_stream_header_t* result);
    abi_status_t (*read_jump_table)(const formats_script_jumps_request_t* request,
                                    formats_script_jumps_result_t* result);
    abi_status_t (*step_instruction)(const formats_script_step_request_t* request,
                                     formats_script_step_result_t* result);
    abi_status_t (*validate_stream)(const formats_script_buffer_request_t* request,
                                    formats_script_validate_result_t* result);
} formats_script_api_t;

/* Returns the static v1 function table. The host wires this pointer in its
 * composition root; there is no registry, service locator or dynamic lookup. */
FORMATS_SCRIPT_PUBLIC const formats_script_api_t* formats_script_api(void);

#ifdef __cplusplus
}
#endif
