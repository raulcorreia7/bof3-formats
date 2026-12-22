#pragma once

/* PlayStation TIM texture and CLUT codec ABI (4/8/16/24-bit plus RGB555 and
 * RGBA8888 conversion). All boundary records start with abi_header_t; callers
 * own every input/output buffer. */

#include <core/abi.h>

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C"
{
#endif

#define FORMATS_TIM_API_VERSION ABI_MAKE_VERSION(1, 0, 0)
#define FORMATS_TIM_MAGIC 0x10u
#define FORMATS_TIM_HEADER_BYTES 8u
#define FORMATS_TIM_BLOCK_HEADER_BYTES 12u
#define FORMATS_TIM_FLAG_MODE_MASK 0x07u
#define FORMATS_TIM_FLAG_HAS_CLUT 0x08u

#define FORMATS_TIM_MODE_4BPP 0u
#define FORMATS_TIM_MODE_8BPP 1u
#define FORMATS_TIM_MODE_16BPP 2u
#define FORMATS_TIM_MODE_24BPP 3u

#define FORMATS_TIM_COLOR_EXPAND 0u
#define FORMATS_TIM_COLOR_SHIFT 1u

#define FORMATS_TIM_ALPHA_OPAQUE 255u
#define FORMATS_TIM_ALPHA_TRANSPARENT 0u

#if defined(_WIN32)
#define FORMATS_TIM_PUBLIC
#elif defined(__GNUC__) || defined(__clang__)
#define FORMATS_TIM_PUBLIC __attribute__((visibility("default")))
#else
#define FORMATS_TIM_PUBLIC
#endif

typedef struct formats_tim_block_info
{
    uint16_t vram_x;
    uint16_t vram_y;
    uint16_t word_width;
    uint16_t height;
    size_t data_offset;
    size_t data_bytes;
} formats_tim_block_info_t;

typedef struct formats_tim_inspect_request
{
    abi_header_t header;
    const uint8_t* data;
    size_t size;
} formats_tim_inspect_request_t;

typedef struct formats_tim_inspect_result
{
    abi_header_t header;
    uint32_t mode;
    uint32_t has_clut;
    uint32_t pixel_width;
    uint32_t pixel_height;
    formats_tim_block_info_t clut;
    formats_tim_block_info_t image;
} formats_tim_inspect_result_t;

typedef struct formats_tim_decode_request
{
    abi_header_t header;
    const uint8_t* data;
    size_t size;
    uint32_t clut_row;
    uint32_t color_mode;
    uint32_t zero_is_transparent;
    uint32_t reserved;
    uint8_t* out_rgba;
    size_t out_capacity;
} formats_tim_decode_request_t;

typedef struct formats_tim_decode_result
{
    abi_header_t header;
    uint32_t pixel_width;
    uint32_t pixel_height;
    size_t bytes_written;
    size_t bytes_needed;
} formats_tim_decode_result_t;

typedef struct formats_tim_encode_request
{
    abi_header_t header;
    uint32_t mode;
    uint32_t has_clut;
    uint16_t clut_x;
    uint16_t clut_y;
    uint16_t clut_word_width;
    uint16_t clut_height;
    const uint8_t* clut_data;
    size_t clut_size;
    uint16_t image_x;
    uint16_t image_y;
    uint16_t image_word_width;
    uint16_t image_height;
    const uint8_t* image_data;
    size_t image_size;
    uint8_t* out_data;
    size_t out_capacity;
} formats_tim_encode_request_t;

typedef struct formats_tim_encode_result
{
    abi_header_t header;
    size_t bytes_written;
    size_t bytes_needed;
} formats_tim_encode_result_t;

typedef struct formats_tim_rgb555_to_rgba_request
{
    abi_header_t header;
    const uint16_t* src_rgb555;
    size_t pixel_count;
    uint32_t color_mode;
    uint32_t zero_is_transparent;
    uint8_t* out_rgba;
    size_t out_capacity;
} formats_tim_rgb555_to_rgba_request_t;

typedef struct formats_tim_rgba_to_rgb555_request
{
    abi_header_t header;
    const uint8_t* src_rgba;
    size_t pixel_count;
    uint8_t alpha_threshold;
    uint8_t stp_for_semi;
    uint16_t reserved;
    uint16_t* out_rgb555;
    size_t out_capacity_words;
} formats_tim_rgba_to_rgb555_request_t;

typedef struct formats_tim_convert_result
{
    abi_header_t header;
    size_t pixels_written;
    size_t units_needed;
} formats_tim_convert_result_t;

typedef struct formats_tim_api_table
{
    abi_header_t header;
    abi_status_t (*inspect)(const formats_tim_inspect_request_t* request,
                            formats_tim_inspect_result_t* result);
    abi_status_t (*decode_rgba)(const formats_tim_decode_request_t* request,
                                formats_tim_decode_result_t* result);
    abi_status_t (*encode)(const formats_tim_encode_request_t* request,
                           formats_tim_encode_result_t* result);
    abi_status_t (*rgb555_to_rgba8888)(const formats_tim_rgb555_to_rgba_request_t* request,
                                       formats_tim_convert_result_t* result);
    abi_status_t (*rgba8888_to_rgb555)(const formats_tim_rgba_to_rgb555_request_t* request,
                                       formats_tim_convert_result_t* result);
} formats_tim_api_t;

FORMATS_TIM_PUBLIC const formats_tim_api_t* formats_tim_api(void);

#ifdef __cplusplus
}
#endif
