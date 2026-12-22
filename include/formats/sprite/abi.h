#pragma once

/* Sprite format leaf ABI. All boundary records start with abi_header_t. The
 * implementation is pure C++23 behind a C11-compatible function table; callers
 * own every input and output buffer. */

#include <core/abi.h>

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C"
{
#endif

#define FORMATS_SPRITE_API_VERSION ABI_MAKE_VERSION(1, 0, 0)
#define FORMATS_SPRITE_MAGIC 0x52505342U
#define FORMATS_SPRITE_FORMAT_VERSION 1U
#define FORMATS_SPRITE_HEADER_BYTES 24U
#define FORMATS_SPRITE_FRAME_RECORD_BYTES 20U
#define FORMATS_SPRITE_CLIP_RECORD_BYTES 12U
#define FORMATS_SPRITE_CLIP_FRAME_RECORD_BYTES 8U
#define FORMATS_SPRITE_FRAME_FLAG_FLIP_H 1U
#define FORMATS_SPRITE_FRAME_FLAG_FLIP_V 2U
#define FORMATS_SPRITE_CLIP_FLAG_LOOP 1U

#if defined(_WIN32)
#define FORMATS_SPRITE_PUBLIC
#elif defined(__GNUC__) || defined(__clang__)
#define FORMATS_SPRITE_PUBLIC __attribute__((visibility("default")))
#else
#define FORMATS_SPRITE_PUBLIC
#endif

typedef struct formats_sprite_sheet_desc
{
    abi_header_t header;
    uint16_t sheet_width;
    uint16_t sheet_height;
    uint16_t frame_count;
    uint16_t clip_count;
    uint32_t clip_frame_count;
    uint16_t flags;
    uint16_t reserved;
} formats_sprite_sheet_desc_t;

typedef struct formats_sprite_frame
{
    abi_header_t header;
    uint32_t frame_id;
    uint16_t x;
    uint16_t y;
    uint16_t w;
    uint16_t h;
    int16_t pivot_x;
    int16_t pivot_y;
    uint16_t palette_index;
    uint16_t flags;
} formats_sprite_frame_t;

typedef struct formats_sprite_clip
{
    abi_header_t header;
    uint32_t clip_id;
    uint32_t first_frame_index;
    uint16_t frame_ref_count;
    uint16_t flags;
} formats_sprite_clip_t;

typedef struct formats_sprite_clip_frame
{
    abi_header_t header;
    uint32_t frame_array_index;
    uint16_t duration_ticks;
    uint16_t reserved;
} formats_sprite_clip_frame_t;

typedef struct formats_sprite_buffer_request
{
    abi_header_t header;
    const uint8_t* data;
    size_t data_size;
} formats_sprite_buffer_request_t;

typedef struct formats_sprite_encode_request
{
    abi_header_t header;
    const formats_sprite_sheet_desc_t* desc;
    const formats_sprite_frame_t* frames;
    size_t frame_count;
    const formats_sprite_clip_t* clips;
    size_t clip_count;
    const formats_sprite_clip_frame_t* clip_frames;
    size_t clip_frame_count;
    uint8_t* out_data;
    size_t out_capacity;
} formats_sprite_encode_request_t;

typedef struct formats_sprite_encode_result
{
    abi_header_t header;
    size_t bytes_written;
} formats_sprite_encode_result_t;

typedef struct formats_sprite_decode_request
{
    abi_header_t header;
    const uint8_t* data;
    size_t data_size;
    formats_sprite_frame_t* out_frames;
    size_t frame_capacity;
    formats_sprite_clip_t* out_clips;
    size_t clip_capacity;
    formats_sprite_clip_frame_t* out_clip_frames;
    size_t clip_frame_capacity;
} formats_sprite_decode_request_t;

typedef struct formats_sprite_decode_result
{
    abi_header_t header;
    formats_sprite_sheet_desc_t desc;
    size_t frames_written;
    size_t clips_written;
    size_t clip_frames_written;
} formats_sprite_decode_result_t;

typedef struct formats_sprite_find_frame_request
{
    abi_header_t header;
    const uint8_t* data;
    size_t data_size;
    uint32_t frame_id;
} formats_sprite_find_frame_request_t;

typedef struct formats_sprite_index_request
{
    abi_header_t header;
    const uint8_t* data;
    size_t data_size;
    uint32_t index;
} formats_sprite_index_request_t;

typedef struct formats_sprite_frame_result
{
    abi_header_t header;
    uint32_t array_index;
    uint32_t reserved;
    formats_sprite_frame_t frame;
} formats_sprite_frame_result_t;

typedef struct formats_sprite_find_clip_request
{
    abi_header_t header;
    const uint8_t* data;
    size_t data_size;
    uint32_t clip_id;
} formats_sprite_find_clip_request_t;

typedef struct formats_sprite_clip_result
{
    abi_header_t header;
    uint32_t array_index;
    uint32_t reserved;
    formats_sprite_clip_t clip;
} formats_sprite_clip_result_t;

typedef struct formats_sprite_api_table
{
    abi_header_t header;
    abi_status_t (*validate_sheet)(const formats_sprite_buffer_request_t* request,
                                   formats_sprite_sheet_desc_t* result);
    abi_status_t (*encode_sheet)(const formats_sprite_encode_request_t* request,
                                 formats_sprite_encode_result_t* result);
    abi_status_t (*decode_sheet)(const formats_sprite_decode_request_t* request,
                                 formats_sprite_decode_result_t* result);
    abi_status_t (*find_frame)(const formats_sprite_find_frame_request_t* request,
                               formats_sprite_frame_result_t* result);
    abi_status_t (*get_frame_at)(const formats_sprite_index_request_t* request,
                                 formats_sprite_frame_result_t* result);
    abi_status_t (*find_clip)(const formats_sprite_find_clip_request_t* request,
                              formats_sprite_clip_result_t* result);
} formats_sprite_api_t;

FORMATS_SPRITE_PUBLIC const formats_sprite_api_t* formats_sprite_api(void);

#ifdef __cplusplus
}
#endif
