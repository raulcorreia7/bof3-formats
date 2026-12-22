#pragma once

/* Character bundle and VRAM window-skin format leaf ABI. All boundary records
 * start with abi_header_t. The implementation is pure C++23 behind a
 * C11-compatible function table; callers own every input and output buffer. */

#include <core/abi.h>

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C"
{
#endif

#define FORMATS_CHARACTER_API_VERSION ABI_MAKE_VERSION(1, 0, 0)
#define FORMATS_CHARACTER_MAGIC 0x42434852u
#define FORMATS_CHARACTER_FORMAT_VERSION 1u
#define FORMATS_CHARACTER_SECTION_COUNT 3u
#define FORMATS_CHARACTER_SECTION_BASE_OFFSET 0x0Cu
#define FORMATS_CHARACTER_LOAD_ADDRESS 0x8003B800u
#define FORMATS_CHARACTER_PALETTE_COLORS 32u

#define FORMATS_CHARACTER_HEADER_BYTES 32u
#define FORMATS_CHARACTER_VRAM_RECT_BYTES 16u
#define FORMATS_CHARACTER_CLUT_ENTRY_BYTES 12u
#define FORMATS_CHARACTER_ANIM_ENTRY_BYTES 12u
#define FORMATS_CHARACTER_FRAME_BYTES 16u

#define FORMATS_CHARACTER_VRAM_WIDTH 1024u
#define FORMATS_CHARACTER_VRAM_HEIGHT 512u
#define FORMATS_CHARACTER_UPLOAD_SIDE 32u
#define FORMATS_CHARACTER_TPAGE_COL_WORDS 64u
#define FORMATS_CHARACTER_TPAGE_ROW_ROWS 256u
#define FORMATS_CHARACTER_CLUT_COL_WORDS 16u
#define FORMATS_CHARACTER_WINDOW_TILE_PX 8u

#if defined(_WIN32)
#define FORMATS_CHARACTER_PUBLIC
#elif defined(__GNUC__) || defined(__clang__)
#define FORMATS_CHARACTER_PUBLIC __attribute__((visibility("default")))
#else
#define FORMATS_CHARACTER_PUBLIC
#endif

typedef struct formats_character_vram_rect
{
    abi_header_t header;
    uint32_t rect_id;
    uint16_t x;
    uint16_t y;
    uint16_t width;
    uint16_t height;
    uint8_t bpp;
    uint8_t page_column;
    uint8_t page_row;
    uint8_t flags;
} formats_character_vram_rect_t;

typedef struct formats_character_clut_entry
{
    abi_header_t header;
    uint32_t clut_id;
    uint16_t x;
    uint16_t y;
    uint16_t color_count;
    uint16_t bank_index;
} formats_character_clut_entry_t;

typedef struct formats_character_anim_entry
{
    abi_header_t header;
    uint32_t anim_id;
    uint16_t first_frame_index;
    uint16_t frame_count;
    uint16_t ticks_per_frame;
    uint16_t flags;
} formats_character_anim_entry_t;

typedef struct formats_character_frame
{
    abi_header_t header;
    uint32_t frame_id;
    uint16_t vram_rect_index;
    uint16_t clut_index;
    uint8_t u;
    uint8_t v;
    uint8_t width;
    uint8_t height;
    int16_t origin_x;
    int16_t origin_y;
} formats_character_frame_t;

typedef struct formats_character_bundle_desc
{
    abi_header_t header;
    uint32_t character_id;
    uint16_t format_version;
    uint16_t section_count;
    uint16_t vram_rect_count;
    uint16_t clut_count;
    uint16_t anim_count;
    uint16_t frame_count;
    uint32_t flags;
    uint32_t reserved;
} formats_character_bundle_desc_t;

typedef struct formats_character_buffer_request
{
    abi_header_t header;
    const uint8_t* data;
    size_t data_size;
} formats_character_buffer_request_t;

typedef struct formats_character_encode_request
{
    abi_header_t header;
    const formats_character_bundle_desc_t* desc;
    const formats_character_vram_rect_t* vram_rects;
    size_t vram_rect_count;
    const formats_character_clut_entry_t* cluts;
    size_t clut_count;
    const formats_character_anim_entry_t* anims;
    size_t anim_count;
    const formats_character_frame_t* frames;
    size_t frame_count;
    uint8_t* out_data;
    size_t out_capacity;
} formats_character_encode_request_t;

typedef struct formats_character_encode_result
{
    abi_header_t header;
    size_t bytes_written;
} formats_character_encode_result_t;

typedef struct formats_character_decode_request
{
    abi_header_t header;
    const uint8_t* data;
    size_t data_size;
    formats_character_vram_rect_t* out_vram_rects;
    size_t vram_rect_capacity;
    formats_character_clut_entry_t* out_cluts;
    size_t clut_capacity;
    formats_character_anim_entry_t* out_anims;
    size_t anim_capacity;
    formats_character_frame_t* out_frames;
    size_t frame_capacity;
} formats_character_decode_request_t;

typedef struct formats_character_decode_result
{
    abi_header_t header;
    formats_character_bundle_desc_t desc;
    size_t vram_rects_written;
    size_t cluts_written;
    size_t anims_written;
    size_t frames_written;
} formats_character_decode_result_t;

typedef struct formats_character_lookup_request
{
    abi_header_t header;
    const uint8_t* data;
    size_t data_size;
    uint32_t target_id;
} formats_character_lookup_request_t;

typedef struct formats_character_anim_result
{
    abi_header_t header;
    uint32_t array_index;
    uint32_t reserved;
    formats_character_anim_entry_t anim;
} formats_character_anim_result_t;

typedef struct formats_character_frame_result
{
    abi_header_t header;
    uint32_t array_index;
    uint32_t reserved;
    formats_character_frame_t frame;
} formats_character_frame_result_t;

typedef struct formats_character_vram_query
{
    abi_header_t header;
    uint16_t x;
    uint16_t y;
    uint16_t texel_width;
    uint8_t bpp;
    uint8_t blend_mode;
} formats_character_vram_query_t;

typedef struct formats_character_vram_coords
{
    abi_header_t header;
    uint16_t tpage_word;
    uint16_t clut_word;
    uint16_t page_column;
    uint16_t page_row;
    uint16_t texel_offset_x;
    uint16_t texel_offset_y;
    uint16_t aligned_words_per_row;
    uint8_t clut_aligned;
    uint8_t in_bounds;
} formats_character_vram_coords_t;

typedef struct formats_character_window_query
{
    abi_header_t header;
    int32_t screen_x;
    int32_t screen_y;
    uint32_t width_px;
    uint32_t height_px;
    uint32_t tile_size_px;
    uint32_t border_px;
} formats_character_window_query_t;

typedef struct formats_character_window_rect
{
    abi_header_t header;
    int32_t inner_x;
    int32_t inner_y;
    uint32_t inner_width_px;
    uint32_t inner_height_px;
    uint32_t tile_cols;
    uint32_t tile_rows;
    uint32_t total_tiles;
    uint32_t aligned;
} formats_character_window_rect_t;

typedef struct formats_character_api_table
{
    abi_header_t header;
    abi_status_t (*validate_bundle)(const formats_character_buffer_request_t* request,
                                    formats_character_bundle_desc_t* result);
    abi_status_t (*encode_bundle)(const formats_character_encode_request_t* request,
                                  formats_character_encode_result_t* result);
    abi_status_t (*decode_bundle)(const formats_character_decode_request_t* request,
                                  formats_character_decode_result_t* result);
    abi_status_t (*lookup_anim)(const formats_character_lookup_request_t* request,
                                formats_character_anim_result_t* result);
    abi_status_t (*lookup_frame)(const formats_character_lookup_request_t* request,
                                 formats_character_frame_result_t* result);
    abi_status_t (*compute_vram_coords)(const formats_character_vram_query_t* request,
                                        formats_character_vram_coords_t* result);
    abi_status_t (*compute_window_rect)(const formats_character_window_query_t* request,
                                        formats_character_window_rect_t* result);
} formats_character_api_t;

/* Returns the static v1 function table. The host wires this pointer in its
 * composition root; there is no registry, service locator or dynamic lookup. */
FORMATS_CHARACTER_PUBLIC const formats_character_api_t* formats_character_api(void);

#ifdef __cplusplus
}
#endif
