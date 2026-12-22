#ifndef FORMATS_AUDIO_ABI_H
#define FORMATS_AUDIO_ABI_H

/* Audio format leaf ABI covering PS1 VAG/SPU ADPCM, VAB banks, SEQ/SEP
 * sequences, and CD-ROM XA-ADPCM 4/8-bit mono/stereo sectors. All boundary
 * records start with abi_header_t; callers own every input/output buffer. */

#include <core/abi.h>

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C"
{
#endif

#define FORMATS_AUDIO_API_VERSION ABI_MAKE_VERSION(1, 0, 0)
#define FORMATS_AUDIO_ADPCM_BLOCK_BYTES 16u
#define FORMATS_AUDIO_ADPCM_BLOCK_SAMPLES 28u
#define FORMATS_AUDIO_ADPCM_FLAG_END 0x01u
#define FORMATS_AUDIO_ADPCM_FLAG_REPEAT 0x02u
#define FORMATS_AUDIO_ADPCM_FLAG_LOOP_START 0x04u
#define FORMATS_AUDIO_VAB_HEADER_MIN_BYTES 32u
#define FORMATS_AUDIO_VAB_PROGRAM_COUNT 128u
#define FORMATS_AUDIO_VAB_PROGRAM_BYTES 16u
#define FORMATS_AUDIO_VAB_TONES_PER_PROGRAM 16u
#define FORMATS_AUDIO_VAB_TONE_BYTES 32u
#define FORMATS_AUDIO_VAB_SIZE_ENTRIES 256u
#define FORMATS_AUDIO_VAB_TONE_MODE_REVERB 0x04u
#define FORMATS_AUDIO_VAB_SAMPLE_RATE_HZ 44100u
#define FORMATS_AUDIO_SEQ_SEP_HEADER_BYTES 6u
#define FORMATS_AUDIO_SEQ_FILE_HEADER_BYTES 15u
#define FORMATS_AUDIO_SEQ_ENTRY_HEADER_BYTES 13u
#define FORMATS_AUDIO_SEQ_FORMAT_AUTO 0u
#define FORMATS_AUDIO_SEQ_FORMAT_SEP 1u
#define FORMATS_AUDIO_SEQ_FORMAT_SEQ 2u
#define FORMATS_AUDIO_SEQ_PROBLEM_NONE 0u
#define FORMATS_AUDIO_SEQ_PROBLEM_UNRUNNABLE_STATUS 1u
#define FORMATS_AUDIO_SEQ_PROBLEM_REDUNDANT_STATUS 2u
#define FORMATS_AUDIO_SEQ_PROBLEM_NO_END_OF_TRACK 3u
#define FORMATS_AUDIO_XA_SECTOR_BYTES 2336u
#define FORMATS_AUDIO_XA_SUBHEADER_BYTES 8u
#define FORMATS_AUDIO_XA_RATE_HIGH_HZ 37800u
#define FORMATS_AUDIO_XA_RATE_LOW_HZ 18900u
#define FORMATS_AUDIO_XA_SUBMODE_AUDIO 0x04u
#define FORMATS_AUDIO_XA_SUBMODE_EOF 0x80u
#define FORMATS_AUDIO_XA_MAX_SAMPLES_PER_SECTOR (18u * 4u * 2u * 28u)

#if defined(_WIN32)
#define FORMATS_AUDIO_PUBLIC
#elif defined(__GNUC__) || defined(__clang__)
#define FORMATS_AUDIO_PUBLIC __attribute__((visibility("default")))
#else
#define FORMATS_AUDIO_PUBLIC
#endif

typedef struct formats_audio_adpcm_state
{
    int16_t prev1;
    int16_t prev2;
} formats_audio_adpcm_state_t;
typedef struct formats_audio_adpcm_decode_request
{
    abi_header_t header;
    const uint8_t* block;
    size_t block_size;
    int16_t* samples;
    size_t sample_capacity;
    formats_audio_adpcm_state_t state;
} formats_audio_adpcm_decode_request_t;
typedef struct formats_audio_adpcm_decode_result
{
    abi_header_t header;
    uint32_t sample_count;
    uint8_t flags;
    uint8_t shift;
    uint8_t filter;
    uint8_t reserved;
    formats_audio_adpcm_state_t next_state;
} formats_audio_adpcm_decode_result_t;
typedef struct formats_audio_adpcm_encode_request
{
    abi_header_t header;
    const int16_t* samples;
    size_t sample_count;
    uint8_t flags;
    uint8_t reserved[3];
    uint8_t* block;
    size_t block_capacity;
    formats_audio_adpcm_state_t state;
} formats_audio_adpcm_encode_request_t;
typedef struct formats_audio_adpcm_encode_result
{
    abi_header_t header;
    uint32_t bytes_written;
    formats_audio_adpcm_state_t next_state;
} formats_audio_adpcm_encode_result_t;
typedef struct formats_audio_xa_decode_request
{
    abi_header_t header;
    const uint8_t* sector;
    size_t sector_size;
    int16_t* samples;
    size_t sample_capacity;
    formats_audio_adpcm_state_t left_state;
    formats_audio_adpcm_state_t right_state;
} formats_audio_xa_decode_request_t;
typedef struct formats_audio_xa_decode_result
{
    abi_header_t header;
    uint32_t sample_count;
    uint32_t frame_count;
    uint32_t channels;
    uint32_t sample_rate_hz;
    uint32_t bits_per_sample;
    uint8_t file;
    uint8_t channel;
    uint8_t submode;
    uint8_t coding;
    formats_audio_adpcm_state_t next_left_state;
    formats_audio_adpcm_state_t next_right_state;
} formats_audio_xa_decode_result_t;
typedef struct formats_audio_vab_program
{
    uint8_t tones;
    uint8_t vol;
    uint8_t priority;
    uint8_t mode;
    uint8_t pan;
    uint8_t reserved0;
    int16_t attr;
    uint32_t reserved1;
    uint32_t reserved2;
} formats_audio_vab_program_t;
typedef struct formats_audio_vab_tone
{
    uint8_t storage_block;
    uint8_t tone_slot;
    uint8_t priority;
    uint8_t mode;
    uint8_t vol;
    uint8_t pan;
    uint8_t center_note;
    uint8_t shift;
    uint8_t min_note;
    uint8_t max_note;
    uint8_t vibrato_width;
    uint8_t vibrato_time;
    uint8_t portamento_width;
    uint8_t portamento_time;
    uint8_t pitch_bend_min;
    uint8_t pitch_bend_max;
    uint16_t adsr1;
    uint16_t adsr2;
    int16_t program;
    int16_t vag;
} formats_audio_vab_tone_t;
typedef struct formats_audio_vab_vag
{
    uint32_t index;
    uint32_t offset;
    uint32_t size;
    uint32_t frames;
    uint8_t has_end;
    uint8_t has_loop;
    uint8_t reserved[2];
    uint32_t loop_start_frame;
    uint32_t loop_end_frame;
} formats_audio_vab_vag_t;
typedef struct formats_audio_vab_parse_request
{
    abi_header_t header;
    const uint8_t* vh_data;
    size_t vh_size;
    const uint8_t* vb_data;
    size_t vb_size;
    formats_audio_vab_program_t* programs;
    size_t program_capacity;
    formats_audio_vab_tone_t* tones;
    size_t tone_capacity;
    formats_audio_vab_vag_t* vags;
    size_t vag_capacity;
} formats_audio_vab_parse_request_t;
typedef struct formats_audio_vab_parse_result
{
    abi_header_t header;
    uint32_t version;
    uint32_t id;
    uint32_t file_size;
    uint32_t header_size;
    uint16_t program_count;
    uint16_t declared_tones;
    uint16_t usable_tones;
    uint16_t vag_count;
    uint8_t master_vol;
    uint8_t master_pan;
    uint8_t attr1;
    uint8_t attr2;
    uint32_t programs_written;
    uint32_t tones_written;
    uint32_t vags_written;
} formats_audio_vab_parse_result_t;
typedef struct formats_audio_seq_info
{
    uint16_t seq_id;
    uint16_t resolution;
    uint32_t tempo_us;
    uint8_t time_num;
    uint8_t time_den;
    uint8_t reserved[2];
    uint32_t data_offset;
    uint32_t data_size;
} formats_audio_seq_info_t;
typedef struct formats_audio_seq_parse_request
{
    abi_header_t header;
    const uint8_t* data;
    size_t data_size;
    uint32_t format_hint;
    formats_audio_seq_info_t* sequences;
    size_t sequence_capacity;
} formats_audio_seq_parse_request_t;
typedef struct formats_audio_seq_parse_result
{
    abi_header_t header;
    uint32_t format;
    uint32_t version;
    uint32_t sequence_count;
    uint32_t sequences_written;
} formats_audio_seq_parse_result_t;
typedef struct formats_audio_seq_event_request
{
    abi_header_t header;
    const uint8_t* stream;
    size_t stream_size;
    size_t offset;
    uint8_t running_status;
    uint8_t reserved[3];
} formats_audio_seq_event_request_t;
typedef struct formats_audio_seq_event_result
{
    abi_header_t header;
    uint32_t delta;
    uint8_t status;
    uint8_t channel;
    uint8_t data1;
    uint8_t data2;
    uint8_t meta_type;
    uint8_t status_byte;
    uint8_t next_running_status;
    uint8_t end_of_stream;
    size_t meta_offset;
    size_t meta_size;
    size_t next_offset;
} formats_audio_seq_event_result_t;
typedef struct formats_audio_seq_validate_request
{
    abi_header_t header;
    const uint8_t* data;
    size_t data_size;
    uint32_t format_hint;
} formats_audio_seq_validate_request_t;
typedef struct formats_audio_seq_validate_result
{
    abi_header_t header;
    uint32_t valid;
    uint32_t problem_code;
    uint32_t sequence_count;
    uint32_t event_count;
} formats_audio_seq_validate_result_t;

typedef struct formats_audio_api_table
{
    abi_header_t header;
    abi_status_t (*decode_adpcm_block)(const formats_audio_adpcm_decode_request_t* request,
                                       formats_audio_adpcm_decode_result_t* result);
    abi_status_t (*encode_adpcm_block)(const formats_audio_adpcm_encode_request_t* request,
                                       formats_audio_adpcm_encode_result_t* result);
    abi_status_t (*decode_xa_sector)(const formats_audio_xa_decode_request_t* request,
                                     formats_audio_xa_decode_result_t* result);
    abi_status_t (*parse_vab_header)(const formats_audio_vab_parse_request_t* request,
                                     formats_audio_vab_parse_result_t* result);
    abi_status_t (*parse_seq_header)(const formats_audio_seq_parse_request_t* request,
                                     formats_audio_seq_parse_result_t* result);
    abi_status_t (*read_seq_event)(const formats_audio_seq_event_request_t* request,
                                   formats_audio_seq_event_result_t* result);
    abi_status_t (*validate_seq)(const formats_audio_seq_validate_request_t* request,
                                 formats_audio_seq_validate_result_t* result);
} formats_audio_api_t;

FORMATS_AUDIO_PUBLIC const formats_audio_api_t* formats_audio_api(void);

#ifdef __cplusplus
}
#endif

#endif /* FORMATS_AUDIO_ABI_H */
