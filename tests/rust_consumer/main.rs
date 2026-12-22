#![allow(dead_code)]

use std::ffi::c_char;

const API_VERSION: u32 = (1 << 16) | (0 << 8) | 0;
const CARD_BYTES: usize = 128 * 1024;
const FRAME_BYTES: usize = 128;
const SLOT_COUNT: u32 = 15;
const EXPECTED_BLANK_FNV: u64 = 0xdcf163e71e7152b;
const EXPECTED_SLOT2_FNV: u64 = 0x10195ad5abb65b07;
const LEAF_COUNT: usize = 16;

#[repr(C)]
#[derive(Clone, Copy)]
struct AbiHeader {
    abi_version: u32,
    struct_size: u32,
}

#[repr(C)]
struct FormatRequest {
    header: AbiHeader,
    card: *mut u8,
    card_size: usize,
}

#[repr(C)]
struct ValidateRequest {
    header: AbiHeader,
    card: *const u8,
    card_size: usize,
}

#[repr(C)]
struct ValidateResult {
    header: AbiHeader,
    valid: u32,
    reserved: u32,
}

#[repr(C)]
struct ChecksumRequest {
    header: AbiHeader,
    frame: *const u8,
    frame_size: usize,
}

#[repr(C)]
struct ChecksumResult {
    header: AbiHeader,
    checksum: u8,
    reserved: [u8; 3],
}

#[repr(C)]
struct SlotRequest {
    header: AbiHeader,
    card: *const u8,
    card_size: usize,
    slot: u32,
}

#[repr(C)]
struct SlotResult {
    header: AbiHeader,
    occupied: u32,
    writable_single_block: u32,
    name_length: u32,
    filename: [c_char; 21],
}

#[repr(C)]
struct WriteSlotRequest {
    header: AbiHeader,
    card: *mut u8,
    card_size: usize,
    slot: u32,
    filename: *const c_char,
    filename_size: usize,
}

#[repr(C)]
struct MemcardApi {
    header: AbiHeader,
    frame_checksum: unsafe extern "C" fn(*const ChecksumRequest, *mut ChecksumResult) -> u32,
    format_blank: unsafe extern "C" fn(*const FormatRequest) -> u32,
    validate_image: unsafe extern "C" fn(*const ValidateRequest, *mut ValidateResult) -> u32,
    read_slot: unsafe extern "C" fn(*const SlotRequest, *mut SlotResult) -> u32,
    write_slot_entry: unsafe extern "C" fn(*const WriteSlotRequest) -> u32,
}

unsafe extern "C" {
    fn formats_memcard_api() -> *const MemcardApi;
    fn formats_emi_api() -> *const AbiHeader;
    fn formats_lzss_api() -> *const AbiHeader;
    fn formats_tim_api() -> *const AbiHeader;
    fn formats_sprite_api() -> *const AbiHeader;
    fn formats_character_api() -> *const AbiHeader;
    fn formats_area_api() -> *const AbiHeader;
    fn formats_text_api() -> *const AbiHeader;
    fn formats_font_api() -> *const AbiHeader;
    fn formats_audio_api() -> *const AbiHeader;
    fn formats_str_api() -> *const AbiHeader;
    fn formats_disc_api() -> *const AbiHeader;
    fn formats_exe_api() -> *const AbiHeader;
    fn formats_script_api() -> *const AbiHeader;
    fn formats_tables_api() -> *const AbiHeader;
    fn formats_pk4_api() -> *const AbiHeader;
}

fn header(size: usize) -> AbiHeader {
    AbiHeader { abi_version: API_VERSION, struct_size: size as u32 }
}

fn fnv1a(data: &[u8]) -> u64 {
    let mut hash: u64 = 0xcbf29ce484222325;
    for &byte in data {
        hash ^= u64::from(byte);
        hash = hash.wrapping_mul(0x100000001b3);
    }
    hash
}

fn check_table(ptr: *const AbiHeader, name: &str) {
    assert!(!ptr.is_null(), "{name} api pointer is null");
    let hdr = unsafe { *ptr };
    assert_eq!(hdr.abi_version, API_VERSION, "{name} abi version mismatch");
    assert!(hdr.struct_size as usize > std::mem::size_of::<AbiHeader>(), "{name} table empty");
}

fn main() {
    unsafe {
        let api = formats_memcard_api();
        assert!(!api.is_null());
        let api = &*api;
        assert_eq!(api.header.abi_version, API_VERSION);
        assert_eq!(api.header.struct_size as usize, std::mem::size_of::<MemcardApi>());

        let mut card = vec![0u8; CARD_BYTES];
        let format = FormatRequest {
            header: header(std::mem::size_of::<FormatRequest>()),
            card: card.as_mut_ptr(),
            card_size: card.len(),
        };
        assert_eq!((api.format_blank)(&format), 0);
        assert_eq!(card[0], b'M');
        assert_eq!(card[1], b'C');
        assert_eq!(fnv1a(&card), EXPECTED_BLANK_FNV);

        let name = b"BASLUS-00422BOF30001";
        let write = WriteSlotRequest {
            header: header(std::mem::size_of::<WriteSlotRequest>()),
            card: card.as_mut_ptr(),
            card_size: card.len(),
            slot: 2,
            filename: name.as_ptr().cast::<c_char>(),
            filename_size: name.len(),
        };
        assert_eq!((api.write_slot_entry)(&write), 0);
        assert_eq!(fnv1a(&card), EXPECTED_SLOT2_FNV);

        let mut slot_result = SlotResult {
            header: header(0),
            occupied: 0,
            writable_single_block: 0,
            name_length: 0,
            filename: [0; 21],
        };
        let slot = SlotRequest {
            header: header(std::mem::size_of::<SlotRequest>()),
            card: card.as_ptr(),
            card_size: card.len(),
            slot: 2,
        };
        assert_eq!((api.read_slot)(&slot, &mut slot_result), 0);
        assert_eq!(slot_result.occupied, 1);
        assert_eq!(slot_result.name_length as usize, name.len());
        let bad_slot = SlotRequest { slot: SLOT_COUNT + 1, ..slot };
        assert_eq!((api.read_slot)(&bad_slot, &mut slot_result), 1);

        check_table(formats_emi_api(), "emi");
        check_table(formats_lzss_api(), "lzss");
        check_table(formats_tim_api(), "tim");
        check_table(formats_sprite_api(), "sprite");
        check_table(formats_character_api(), "character");
        check_table(formats_area_api(), "area");
        check_table(formats_text_api(), "text");
        check_table(formats_font_api(), "font");
        check_table(formats_audio_api(), "audio");
        check_table(formats_str_api(), "str");
        check_table(formats_disc_api(), "disc");
        check_table(formats_exe_api(), "exe");
        check_table(formats_script_api(), "script");
        check_table(formats_tables_api(), "tables");
        check_table(formats_pk4_api(), "pk4");
    }
    println!("FORMATS_ALL_RUST_CONSUMER_OK leaves={LEAF_COUNT}");
}
