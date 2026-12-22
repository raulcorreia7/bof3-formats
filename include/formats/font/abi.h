#pragma once

/* Font format leaf ABI. All boundary records start with abi_header_t. Provides
 * bitmap font sheet encode/decode/validation (header, glyph box/advance/kerning
 * metrics, packed pixel buffer), 1bpp/4bpp/8bpp glyph unpack to 8-bit indices,
 * and BoF3 message_cell/number_cell atlas coordinate formulas. */

#include <core/abi.h>

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C"
{
#endif

#define FORMATS_FONT_API_VERSION ABI_MAKE_VERSION(1, 0, 0)
#define FORMATS_FONT_MAGIC 0x544E4642U
#define FORMATS_FONT_FORMAT_VERSION 1U
#define FORMATS_FONT_HEADER_BYTES 24U
#define FORMATS_FONT_METRIC_RECORD_BYTES 20U
#define FORMATS_FONT_KERNING_RECORD_BYTES 12U

#define FORMATS_FONT_BPP_1 1U
#define FORMATS_FONT_BPP_4 4U
#define FORMATS_FONT_BPP_8 8U

#define FORMATS_FONT_CELL_WIDTH 8U
#define FORMATS_FONT_CELL_HEIGHT 12U
#define FORMATS_FONT_MESSAGE_COLUMNS 31
#define FORMATS_FONT_MESSAGE_FIRST 0x30
#define FORMATS_FONT_MESSAGE_TOP 0x48
#define FORMATS_FONT_NUMBER_COLUMNS 21
#define FORMATS_FONT_NUMBER_PITCH 12
#define FORMATS_FONT_NUMBER_BIAS 0x5B
#define FORMATS_FONT_TILE_TOP 240U
#define FORMATS_FONT_TILE_SIDE 16U
#define FORMATS_FONT_CLUT_CELL_WORDS 16U
#define FORMATS_FONT_FRAME_CELL_INDEX 1U

#if defined(_WIN32)
#define FORMATS_FONT_PUBLIC
#elif defined(__GNUC__) || defined(__clang__)
#define FORMATS_FONT_PUBLIC __attribute__((visibility("default")))
#else
#define FORMATS_FONT_PUBLIC
#endif

typedef struct formats_font_sheet_desc
{
    abi_header_t header;
    uint16_t bpp;
    uint16_t sheet_width;
    uint16_t sheet_height;
    uint16_t glyph_width;
    uint16_t glyph_height;
    uint16_t metric_count;
    uint16_t kerning_count;
    uint16_t reserved;
    uint32_t pixel_data_bytes;
} formats_font_sheet_desc_t;

typedef struct formats_font_glyph_metric
{
    abi_header_t header;
    uint32_t codepoint;
    uint16_t box_x;
    uint16_t box_y;
    uint16_t box_w;
    uint16_t box_h;
    int16_t bearing_x;
    int16_t bearing_y;
    uint16_t advance_x;
    uint16_t reserved;
} formats_font_glyph_metric_t;

typedef struct formats_font_kerning_pair
{
    abi_header_t header;
    uint32_t left_codepoint;
    uint32_t right_codepoint;
    int16_t offset_x;
    uint16_t reserved;
} formats_font_kerning_pair_t;

typedef struct formats_font_cell_request
{
    abi_header_t header;
    uint8_t value;
    uint8_t reserved[3];
} formats_font_cell_request_t;

typedef struct formats_font_cell_result
{
    abi_header_t header;
    uint16_t u;
    uint16_t v;
} formats_font_cell_result_t;

typedef struct formats_font_unpack_request
{
    abi_header_t header;
    uint32_t width;
    uint32_t height;
    uint32_t bpp;
    uint32_t reserved;
    const uint8_t* src;
    size_t src_size;
    uint8_t* out_indices;
    size_t out_capacity;
} formats_font_unpack_request_t;

typedef struct formats_font_unpack_result
{
    abi_header_t header;
    size_t pixels_written;
} formats_font_unpack_result_t;

typedef struct formats_font_buffer_request
{
    abi_header_t header;
    const uint8_t* data;
    size_t data_size;
} formats_font_buffer_request_t;

typedef struct formats_font_encode_request
{
    abi_header_t header;
    const formats_font_sheet_desc_t* desc;
    const formats_font_glyph_metric_t* metrics;
    size_t metric_count;
    const formats_font_kerning_pair_t* kerning;
    size_t kerning_count;
    const uint8_t* pixels;
    size_t pixel_bytes;
    uint8_t* out_data;
    size_t out_capacity;
} formats_font_encode_request_t;

typedef struct formats_font_encode_result
{
    abi_header_t header;
    size_t bytes_written;
} formats_font_encode_result_t;

typedef struct formats_font_decode_request
{
    abi_header_t header;
    const uint8_t* data;
    size_t data_size;
    formats_font_glyph_metric_t* out_metrics;
    size_t metric_capacity;
    formats_font_kerning_pair_t* out_kerning;
    size_t kerning_capacity;
    uint8_t* out_pixels;
    size_t pixel_capacity;
} formats_font_decode_request_t;

typedef struct formats_font_decode_result
{
    abi_header_t header;
    formats_font_sheet_desc_t desc;
    size_t metrics_written;
    size_t kerning_written;
    size_t pixel_bytes_written;
} formats_font_decode_result_t;

typedef struct formats_font_api_table
{
    abi_header_t header;
    abi_status_t (*message_cell)(const formats_font_cell_request_t* request,
                                 formats_font_cell_result_t* result);
    abi_status_t (*number_cell)(const formats_font_cell_request_t* request,
                                formats_font_cell_result_t* result);
    abi_status_t (*unpack_glyph)(const formats_font_unpack_request_t* request,
                                 formats_font_unpack_result_t* result);
    abi_status_t (*validate_sheet)(const formats_font_buffer_request_t* request,
                                   formats_font_sheet_desc_t* result);
    abi_status_t (*encode_sheet)(const formats_font_encode_request_t* request,
                                 formats_font_encode_result_t* result);
    abi_status_t (*decode_sheet)(const formats_font_decode_request_t* request,
                                 formats_font_decode_result_t* result);
} formats_font_api_t;

FORMATS_FONT_PUBLIC const formats_font_api_t* formats_font_api(void);

#ifdef __cplusplus
}
#endif
