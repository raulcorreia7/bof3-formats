#ifndef FORMATS_DISC_ABI_H
#define FORMATS_DISC_ABI_H

/* Disc format leaf ABI covering PS1 CD-ROM BIN/CUE 2352-byte Mode-2 sectors,
 * EDC CRC-32 and ECMA-130 parity validation/seal, LBA to MSF BCD/decimal
 * conversion, minimal CUE parsing, and ISO-9660 PVD and directory lookup with
 * CD-XA attributes. Callers own every input/output buffer. */

#include <core/abi.h>

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C"
{
#endif

#define FORMATS_DISC_API_VERSION ABI_MAKE_VERSION(1, 0, 0)

#define FORMATS_DISC_RAW_SECTOR_BYTES 2352u
#define FORMATS_DISC_XA_SECTOR_BYTES 2336u
#define FORMATS_DISC_ISO_SECTOR_BYTES 2048u
#define FORMATS_DISC_SYNC_BYTES 12u
#define FORMATS_DISC_RAW_HEADER_OFFSET 12u
#define FORMATS_DISC_RAW_MODE_OFFSET 15u
#define FORMATS_DISC_RAW_SUBHEADER_OFFSET 16u
#define FORMATS_DISC_RAW_SUBMODE_OFFSET 18u
#define FORMATS_DISC_RAW_FORM1_DATA_OFFSET 24u
#define FORMATS_DISC_FORM2_DATA_BYTES 2324u
#define FORMATS_DISC_EDC_OFFSET 2072u
#define FORMATS_DISC_P_PARITY_OFFSET 2076u
#define FORMATS_DISC_Q_PARITY_OFFSET 2248u
#define FORMATS_DISC_P_PARITY_BYTES 172u
#define FORMATS_DISC_Q_PARITY_BYTES 104u
#define FORMATS_DISC_SUBMODE_FORM2 0x20u

#define FORMATS_DISC_SECTORS_PER_SECOND 75u
#define FORMATS_DISC_SECONDS_PER_MINUTE 60u
#define FORMATS_DISC_LEAD_IN_SECTORS 150u

#define FORMATS_DISC_PVD_SECTOR 16u
#define FORMATS_DISC_PVD_ROOT_RECORD_OFFSET 156u
#define FORMATS_DISC_ISO_FLAG_DIRECTORY 0x02u
#define FORMATS_DISC_XA_FORM1_BIT 0x08u
#define FORMATS_DISC_XA_FORM2_BIT 0x10u

#define FORMATS_DISC_SYSTEM_ID_BYTES 32u
#define FORMATS_DISC_VOLUME_ID_BYTES 32u
#define FORMATS_DISC_MAX_NAME_BYTES 128u
#define FORMATS_DISC_MAX_FILE_BYTES 256u

#define FORMATS_DISC_TRACK_AUDIO 0u
#define FORMATS_DISC_TRACK_MODE1_2048 1u
#define FORMATS_DISC_TRACK_MODE1_2352 2u
#define FORMATS_DISC_TRACK_MODE2_2336 3u
#define FORMATS_DISC_TRACK_MODE2_2352 4u

#if defined(_WIN32)
#define FORMATS_DISC_PUBLIC
#elif defined(__GNUC__) || defined(__clang__)
#define FORMATS_DISC_PUBLIC __attribute__((visibility("default")))
#else
#define FORMATS_DISC_PUBLIC
#endif

typedef struct formats_disc_msf
{
    uint8_t minute;
    uint8_t second;
    uint8_t frame;
    uint8_t is_bcd;
} formats_disc_msf_t;

typedef struct formats_disc_lba_to_msf_request
{
    abi_header_t header;
    uint32_t lba;
    uint32_t encode_bcd;
} formats_disc_lba_to_msf_request_t;

typedef struct formats_disc_lba_to_msf_result
{
    abi_header_t header;
    formats_disc_msf_t msf;
} formats_disc_lba_to_msf_result_t;

typedef struct formats_disc_msf_to_lba_request
{
    abi_header_t header;
    formats_disc_msf_t msf;
} formats_disc_msf_to_lba_request_t;

typedef struct formats_disc_msf_to_lba_result
{
    abi_header_t header;
    uint32_t lba;
    uint32_t reserved;
} formats_disc_msf_to_lba_result_t;

typedef struct formats_disc_sector_request
{
    abi_header_t header;
    uint8_t* sector;
    size_t sector_size;
} formats_disc_sector_request_t;

typedef struct formats_disc_sector_validate_request
{
    abi_header_t header;
    const uint8_t* sector;
    size_t sector_size;
} formats_disc_sector_validate_request_t;

typedef struct formats_disc_sector_validate_result
{
    abi_header_t header;
    uint32_t edc;
    uint8_t has_sync;
    uint8_t mode;
    uint8_t is_form2;
    uint8_t edc_valid;
    uint8_t ecc_valid;
    uint8_t reserved[3];
} formats_disc_sector_validate_result_t;

typedef struct formats_disc_read_sector_request
{
    abi_header_t header;
    const uint8_t* image;
    size_t image_size;
    uint32_t lba;
    uint32_t include_subheader;
    uint8_t* out_data;
    size_t out_capacity;
} formats_disc_read_sector_request_t;

typedef struct formats_disc_read_sector_result
{
    abi_header_t header;
    uint32_t bytes_written;
    formats_disc_msf_t address_bcd;
    uint8_t mode;
    uint8_t file;
    uint8_t channel;
    uint8_t submode;
    uint8_t coding;
    uint8_t is_form2;
    uint8_t reserved[2];
} formats_disc_read_sector_result_t;

typedef struct formats_disc_cue_track
{
    uint8_t number;
    uint8_t mode;
    uint8_t has_index00;
    uint8_t has_pregap;
    uint32_t index00;
    uint32_t index01;
    uint32_t pregap;
    char file[FORMATS_DISC_MAX_FILE_BYTES];
} formats_disc_cue_track_t;

typedef struct formats_disc_cue_parse_request
{
    abi_header_t header;
    const char* text;
    size_t text_size;
    formats_disc_cue_track_t* tracks;
    size_t track_capacity;
} formats_disc_cue_parse_request_t;

typedef struct formats_disc_cue_parse_result
{
    abi_header_t header;
    uint32_t track_count;
    uint32_t tracks_written;
} formats_disc_cue_parse_result_t;

typedef struct formats_disc_xa_attributes
{
    uint16_t group_id;
    uint16_t user_id;
    uint16_t attributes;
    uint8_t file_number;
    uint8_t valid;
} formats_disc_xa_attributes_t;

typedef struct formats_disc_iso_entry
{
    uint32_t lba;
    uint32_t size;
    uint8_t flags;
    uint8_t extended_attributes;
    uint8_t is_directory;
    uint8_t is_xa_stream;
    formats_disc_xa_attributes_t xa;
    uint32_t name_length;
    char name[FORMATS_DISC_MAX_NAME_BYTES];
} formats_disc_iso_entry_t;

typedef struct formats_disc_pvd_request
{
    abi_header_t header;
    const uint8_t* data;
    size_t data_size;
} formats_disc_pvd_request_t;

typedef struct formats_disc_pvd_result
{
    abi_header_t header;
    uint32_t volume_space_size;
    uint16_t logical_block_size;
    uint16_t is_raw_image;
    char system_id[FORMATS_DISC_SYSTEM_ID_BYTES + 1u];
    char volume_id[FORMATS_DISC_VOLUME_ID_BYTES + 1u];
    formats_disc_iso_entry_t root;
} formats_disc_pvd_result_t;

typedef struct formats_disc_dir_record_request
{
    abi_header_t header;
    const uint8_t* data;
    size_t data_size;
} formats_disc_dir_record_request_t;

typedef struct formats_disc_dir_record_result
{
    abi_header_t header;
    uint32_t record_length;
    uint32_t empty;
    formats_disc_iso_entry_t entry;
} formats_disc_dir_record_result_t;

typedef struct formats_disc_lookup_request
{
    abi_header_t header;
    const uint8_t* image;
    size_t image_size;
    const char* path;
    size_t path_size;
} formats_disc_lookup_request_t;

typedef struct formats_disc_lookup_result
{
    abi_header_t header;
    formats_disc_iso_entry_t entry;
} formats_disc_lookup_result_t;

typedef struct formats_disc_api_table
{
    abi_header_t header;
    abi_status_t (*lba_to_msf)(const formats_disc_lba_to_msf_request_t* request,
                               formats_disc_lba_to_msf_result_t* result);
    abi_status_t (*msf_to_lba)(const formats_disc_msf_to_lba_request_t* request,
                               formats_disc_msf_to_lba_result_t* result);
    abi_status_t (*validate_sector)(const formats_disc_sector_validate_request_t* request,
                                    formats_disc_sector_validate_result_t* result);
    abi_status_t (*seal_sector)(const formats_disc_sector_request_t* request);
    abi_status_t (*read_sector)(const formats_disc_read_sector_request_t* request,
                                formats_disc_read_sector_result_t* result);
    abi_status_t (*parse_cue)(const formats_disc_cue_parse_request_t* request,
                              formats_disc_cue_parse_result_t* result);
    abi_status_t (*parse_pvd)(const formats_disc_pvd_request_t* request,
                              formats_disc_pvd_result_t* result);
    abi_status_t (*parse_dir_record)(const formats_disc_dir_record_request_t* request,
                                     formats_disc_dir_record_result_t* result);
    abi_status_t (*lookup_path)(const formats_disc_lookup_request_t* request,
                                formats_disc_lookup_result_t* result);
} formats_disc_api_t;

FORMATS_DISC_PUBLIC const formats_disc_api_t* formats_disc_api(void);

#ifdef __cplusplus
}
#endif

#endif /* FORMATS_DISC_ABI_H */
