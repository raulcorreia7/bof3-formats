#pragma once

/* Area format leaf ABI. All boundary records start with abi_header_t. Provides
 * both a structured area record codec (geometry header, cell grid, walkability
 * and trigger flags, exits, camera/light metadata) and a validator/inspector
 * for the packed map bundle layout (0x80104000). */

#include <core/abi.h>

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C"
{
#endif

#define FORMATS_AREA_API_VERSION ABI_MAKE_VERSION(1, 0, 0)
#define FORMATS_AREA_MAGIC 0x41524142U
#define FORMATS_AREA_FORMAT_VERSION 1U
#define FORMATS_AREA_HEADER_BYTES 48U
#define FORMATS_AREA_CELL_RECORD_BYTES 12U
#define FORMATS_AREA_EXIT_RECORD_BYTES 24U

#define FORMATS_AREA_BUNDLE_HEADER_BYTES 0x30U
#define FORMATS_AREA_BUNDLE_CELL_BYTES 4U
#define FORMATS_AREA_BUNDLE_GRID_BYTES 2U
#define FORMATS_AREA_BUNDLE_TILE_BYTES 4U
#define FORMATS_AREA_BUNDLE_RECT_BYTES 4U
#define FORMATS_AREA_BUNDLE_QUAD_BYTES 8U
#define FORMATS_AREA_BUNDLE_SELECTORS 4U
#define FORMATS_AREA_BUNDLE_BASE_WORDS 12U

#define FORMATS_AREA_CELL_FLAG_WALKABLE 0x01U
#define FORMATS_AREA_CELL_FLAG_TRIGGER 0x02U
#define FORMATS_AREA_CELL_FLAG_EXIT 0x04U
#define FORMATS_AREA_CELL_FLAG_WATER 0x08U
#define FORMATS_AREA_CELL_FLAG_BLOCKED 0x10U
#define FORMATS_AREA_CELL_CORNERS 4U

#if defined(_WIN32)
#define FORMATS_AREA_PUBLIC
#elif defined(__GNUC__) || defined(__clang__)
#define FORMATS_AREA_PUBLIC __attribute__((visibility("default")))
#else
#define FORMATS_AREA_PUBLIC
#endif

typedef struct formats_area_desc
{
    abi_header_t header;
    uint16_t width;
    uint16_t height;
    uint16_t cell_size;
    uint16_t scroll_seat;
    uint16_t colour[2];
    int16_t camera_fov_deg_x100;
    int16_t camera_pitch_deg_x100;
    int16_t camera_yaw_deg_x100;
    uint16_t camera_distance;
    uint8_t ambient_rgb[3];
    uint8_t sun_rgb[3];
    int16_t sun_dir_x1000[3];
    uint16_t exit_count;
} formats_area_desc_t;

typedef struct formats_area_cell
{
    abi_header_t header;
    int8_t corners[FORMATS_AREA_CELL_CORNERS];
    uint8_t byte_code;
    uint8_t flags;
    uint8_t height_byte;
    uint8_t reserved;
    uint16_t tile_id;
    uint16_t pad;
} formats_area_cell_t;

typedef struct formats_area_exit
{
    abi_header_t header;
    uint32_t exit_id;
    uint16_t x;
    uint16_t y;
    uint16_t w;
    uint16_t h;
    uint32_t target_area_id;
    uint16_t target_x;
    uint16_t target_y;
    uint16_t facing;
    uint16_t flags;
} formats_area_exit_t;

typedef struct formats_area_bundle_info
{
    abi_header_t header;
    uint8_t width;
    uint8_t height;
    uint16_t colour[2];
    uint16_t scroll_seat;
    uint16_t reserved;
    uint32_t tile_record_count;
    uint32_t list_a_count;
    uint32_t list_b_count;
    uint32_t object_count;
    uint32_t cell_24_count;
    uint32_t has_heights;
    uint32_t rect_counts[FORMATS_AREA_BUNDLE_SELECTORS];
    uint32_t quad_counts[FORMATS_AREA_BUNDLE_SELECTORS];
} formats_area_bundle_info_t;

typedef struct formats_area_buffer_request
{
    abi_header_t header;
    const uint8_t* data;
    size_t data_size;
} formats_area_buffer_request_t;

typedef struct formats_area_encode_request
{
    abi_header_t header;
    const formats_area_desc_t* desc;
    const formats_area_cell_t* cells;
    size_t cell_count;
    const formats_area_exit_t* exits;
    size_t exit_count;
    uint8_t* out_data;
    size_t out_capacity;
} formats_area_encode_request_t;

typedef struct formats_area_encode_result
{
    abi_header_t header;
    size_t bytes_written;
} formats_area_encode_result_t;

typedef struct formats_area_decode_request
{
    abi_header_t header;
    const uint8_t* data;
    size_t data_size;
    formats_area_cell_t* out_cells;
    size_t cell_capacity;
    formats_area_exit_t* out_exits;
    size_t exit_capacity;
} formats_area_decode_request_t;

typedef struct formats_area_decode_result
{
    abi_header_t header;
    formats_area_desc_t desc;
    size_t cells_written;
    size_t exits_written;
} formats_area_decode_result_t;

typedef struct formats_area_api_table
{
    abi_header_t header;
    abi_status_t (*validate_area)(const formats_area_buffer_request_t* request,
                                  formats_area_desc_t* result);
    abi_status_t (*encode_area)(const formats_area_encode_request_t* request,
                                formats_area_encode_result_t* result);
    abi_status_t (*decode_area)(const formats_area_decode_request_t* request,
                                formats_area_decode_result_t* result);
    abi_status_t (*inspect_map_bundle)(const formats_area_buffer_request_t* request,
                                       formats_area_bundle_info_t* result);
} formats_area_api_t;

FORMATS_AREA_PUBLIC const formats_area_api_t* formats_area_api(void);

#ifdef __cplusplus
}
#endif
