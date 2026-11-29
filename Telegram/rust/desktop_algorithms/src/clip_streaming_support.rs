/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/

const HEADER_SIZE: u64 = 8;
const FIND_MOOV_BEFORE: i32 = 128 * 1024;

#[repr(i32)]
enum HeaderAction {
    Stop,
    Supported,
    Skip,
    ReadExtended,
}

#[repr(C)]
pub struct AtomHeader {
    action: HeaderAction,
    length: u32,
}

/// # Safety
/// The header pointer must be readable for eight bytes.
#[no_mangle]
pub unsafe extern "C" fn tg_clip_streaming_header(
    header: *const [u8; 8],
    last_read_position: i32,
) -> AtomHeader {
    if last_read_position >= FIND_MOOV_BEFORE {
        return AtomHeader {
            action: HeaderAction::Stop,
            length: 0,
        };
    }
    let header = unsafe { &*header };
    if &header[4..] == b"moov" {
        return AtomHeader {
            action: HeaderAction::Supported,
            length: 0,
        };
    }

    let length = u32::from_be_bytes(header[..4].try_into().unwrap());
    let action = if length == 1 {
        HeaderAction::ReadExtended
    } else {
        HeaderAction::Skip
    };
    AtomHeader { action, length }
}

/// # Safety
/// A non-null extended_size pointer must be readable for eight bytes.
#[no_mangle]
pub unsafe extern "C" fn tg_clip_streaming_next_position(
    position: i64,
    size: i64,
    length: u32,
    extended_size: *const [u8; 8],
) -> i64 {
    let (length, header_size) = if extended_size.is_null() {
        (u64::from(length), HEADER_SIZE)
    } else {
        (
            u64::from_be_bytes(unsafe { *extended_size }),
            2 * HEADER_SIZE,
        )
    };
    if length < header_size || position < 0 || position > size || length > (size - position) as u64
    {
        return -1;
    }
    position + length as i64
}
