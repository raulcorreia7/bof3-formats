#ifndef FORMATS_STR_ABI_H
#define FORMATS_STR_ABI_H

/* STR video and CD-XA sector demuxer leaf ABI. Parses MDEC STR chunk headers
 * (magic 0x80010160), reassembles multi-sector video frames, and classifies
 * interleaved 2352-byte raw Mode-2 and 2336-byte subheader+payload sectors. */

#include <core/abi.h>

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C"
{
#endif

#define FORMATS_STR_API_VERSION ABI_MAKE_VERSION(1, 0, 0)

#define FORMATS_STR_RAW_SECTOR_BYTES 2352u
#define FORMATS_STR_XA_SECTOR_BYTES 2336u
#define FORMATS_STR_RAW_SUBHEADER_OFFSET 16u
#define FORMATS_STR_SUBHEADER_BYTES 8u
#define FORMATS_STR_CHUNK_HEADER_BYTES 32u
#define FORMATS_STR_CHUNK_DATA_BYTES 2016u
#define FORMATS_STR_VIDEO_SECTOR_USER_BYTES 2048u
#define FORMATS_STR_MDEC_MAGIC 0x80010160u
#define FORMATS_STR_MDEC_TYPE 0x8001u
#define FORMATS_STR_MAX_FRAME_CHUNKS 256u

#define FORMATS_STR_SUBMODE_EOR 0x01u
#define FORMATS_STR_SUBMODE_VIDEO 0x02u
#define FORMATS_STR_SUBMODE_AUDIO 0x04u
#define FORMATS_STR_SUBMODE_DATA 0x08u
#define FORMATS_STR_SUBMODE_TRIGGER 0x10u
#define FORMATS_STR_SUBMODE_FORM2 0x20u
#define FORMATS_STR_SUBMODE_REALTIME 0x40u
#define FORMATS_STR_SUBMODE_EOF 0x80u

#define FORMATS_STR_SECTOR_UNKNOWN 0u
#define FORMATS_STR_SECTOR_VIDEO 1u
#define FORMATS_STR_SECTOR_AUDIO 2u
#define FORMATS_STR_SECTOR_DATA 3u
#define FORMATS_STR_SECTOR_EMPTY 4u

#if defined(_WIN32)
#define FORMATS_STR_PUBLIC
#elif defined(__GNUC__) || defined(__clang__)
#define FORMATS_STR_PUBLIC __attribute__((visibility("default")))
#else
#define FORMATS_STR_PUBLIC
#endif

typedef struct formats_str_chunk_header
{
    uint32_t magic;
    uint16_t type;
    uint16_t chunk_index;
    uint16_t chunk_count;
    uint16_t width;
    uint16_t height;
    uint16_t version;
    uint32_t frame_index;
    uint32_t demuxed_size;
} formats_str_chunk_header_t;

typedef struct formats_str_parse_header_request
{
    abi_header_t header;
    const uint8_t* data;
    size_t data_size;
} formats_str_parse_header_request_t;

typedef struct formats_str_parse_header_result
{
    abi_header_t header;
    formats_str_chunk_header_t chunk;
} formats_str_parse_header_result_t;

typedef struct formats_str_demux_sector_request
{
    abi_header_t header;
    const uint8_t* sector;
    size_t sector_size;
} formats_str_demux_sector_request_t;

typedef struct formats_str_demux_sector_result
{
    abi_header_t header;
    uint32_t kind;
    uint32_t payload_offset;
    uint32_t payload_size;
    uint8_t file;
    uint8_t channel;
    uint8_t submode;
    uint8_t coding;
    uint8_t has_str_header;
    uint8_t is_form2;
    uint8_t is_eof;
    uint8_t is_eor;
    formats_str_chunk_header_t chunk;
} formats_str_demux_sector_result_t;

typedef struct formats_str_reassembler
{
    abi_header_t header;
    uint32_t active;
    uint32_t frame_index;
    uint32_t demuxed_size;
    uint32_t bytes_written;
    uint16_t chunk_count;
    uint16_t received_chunks;
    uint16_t width;
    uint16_t height;
    uint16_t version;
    uint16_t reserved;
    uint64_t received_mask[4];
} formats_str_reassembler_t;

typedef struct formats_str_push_chunk_request
{
    abi_header_t header;
    formats_str_reassembler_t* state;
    const uint8_t* sector_or_payload;
    size_t input_size;
    uint8_t* frame_buffer;
    size_t frame_capacity;
} formats_str_push_chunk_request_t;

typedef struct formats_str_push_chunk_result
{
    abi_header_t header;
    uint32_t frame_complete;
    uint32_t frame_dropped;
    uint32_t duplicate_chunk;
    uint32_t completed_frame_index;
    uint32_t completed_size;
    uint16_t completed_width;
    uint16_t completed_height;
    uint16_t completed_version;
    uint16_t reserved;
} formats_str_push_chunk_result_t;

typedef struct formats_str_api_table
{
    abi_header_t header;
    abi_status_t (*parse_chunk_header)(const formats_str_parse_header_request_t* request,
                                       formats_str_parse_header_result_t* result);
    abi_status_t (*demux_sector)(const formats_str_demux_sector_request_t* request,
                                 formats_str_demux_sector_result_t* result);
    abi_status_t (*reset_reassembler)(formats_str_reassembler_t* state);
    abi_status_t (*push_video_chunk)(const formats_str_push_chunk_request_t* request,
                                     formats_str_push_chunk_result_t* result);
} formats_str_api_t;

FORMATS_STR_PUBLIC const formats_str_api_t* formats_str_api(void);

#ifdef __cplusplus
}
#endif

#endif /* FORMATS_STR_ABI_H */
