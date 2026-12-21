#![allow(dead_code)]

use std::ffi::c_char;

const API_VERSION: u32 = (1 << 16) | (0 << 8) | 0;
const CARD_BYTES: usize = 128 * 1024;
const FRAME_BYTES: usize = 128;
const SLOT_COUNT: u32 = 15;

#[repr(C)]
#[derive(Clone, Copy)]
struct AbiHeader {
    abi_version: u32,
    struct_size: u32,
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
    frame_checksum: unsafe extern "C" fn(
        *const ChecksumRequest,
        *mut ChecksumResult,
    ) -> u32,
    format_blank: unsafe extern "C" fn(*const FormatRequest) -> u32,
    validate_image:
        unsafe extern "C" fn(*const ValidateRequest, *mut ValidateResult) -> u32,
    read_slot: unsafe extern "C" fn(*const SlotRequest, *mut SlotResult) -> u32,
    write_slot_entry: unsafe extern "C" fn(*const WriteSlotRequest) -> u32,
}

unsafe extern "C" {
    fn formats_memcard_api() -> *const MemcardApi;
}

fn header(size: usize) -> AbiHeader {
    AbiHeader {
        abi_version: API_VERSION,
        struct_size: size as u32,
    }
}

fn fnv1a(data: &[u8]) -> u64 {
    let mut hash: u64 = 0xcbf29ce484222325;
    for &byte in data {
        hash ^= u64::from(byte);
        hash = hash.wrapping_mul(0x100000001b3);
    }
    hash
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
        assert_eq!(fnv1a(&card), 0xdcf163e71e7152b);

        let mut validate_result = ValidateResult {
            header: header(0),
            valid: 0,
            reserved: 0,
        };
        let validate = ValidateRequest {
            header: header(std::mem::size_of::<ValidateRequest>()),
            card: card.as_ptr(),
            card_size: card.len(),
        };
        assert_eq!((api.validate_image)(&validate, &mut validate_result), 0);
        assert_eq!(validate_result.valid, 1);

        let frame = [1u8; FRAME_BYTES];
        let mut checksum_result = ChecksumResult {
            header: header(0),
            checksum: 0,
            reserved: [0; 3],
        };
        let checksum = ChecksumRequest {
            header: header(std::mem::size_of::<ChecksumRequest>()),
            frame: frame.as_ptr(),
            frame_size: frame.len(),
        };
        assert_eq!((api.frame_checksum)(&checksum, &mut checksum_result), 0);
        assert_eq!(checksum_result.checksum, 1);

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
        assert_eq!(fnv1a(&card), 0x10195ad5abb65b07);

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
    }
    println!("FORMATS_MEMCARD_RUST_CONSUMER_OK blank_fnv=0xdcf163e71e7152b slot2_fnv=0x10195ad5abb65b07");
}
