/* Telegram Desktop Rust migration, GPL-3.0-or-later. api/api_blocked_peers.cpp,
 * pinned f799b4f. Notices: https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL */

use std::ffi::c_void;

#[repr(u8)]
pub enum RequestAction {
    Send,
    Join,
    Displace,
}

type ReadRow = unsafe extern "C" fn(*const c_void, usize, *mut i32) -> u64;

#[no_mangle]
pub extern "C" fn tdesktop_blocked_peers_notify(blocking: bool, blocked: bool) -> bool {
    blocking == blocked
}

#[no_mangle]
pub extern "C" fn tdesktop_blocked_peers_request_action(
    blocking: bool,
    pending: bool,
    pending_blocking: bool,
) -> RequestAction {
    if !pending {
        RequestAction::Send
    } else if pending_blocking == blocking {
        RequestAction::Join
    } else {
        RequestAction::Displace
    }
}

// Zero means the shared pagination request is already in flight.
#[no_mangle]
pub extern "C" fn tdesktop_blocked_peers_page_limit(pending: bool, offset: i32) -> i32 {
    if pending {
        0
    } else if offset == 0 {
        16
    } else {
        40
    }
}

#[no_mangle]
pub extern "C" fn tdesktop_blocked_peers_slice_total(count: i32, length: i32) -> i32 {
    count.max(length)
}

#[no_mangle]
pub extern "C" fn tdesktop_blocked_peers_updated_total(
    blocking: bool,
    total: i32,
    length: usize,
) -> i32 {
    if blocking {
        total.wrapping_add(1)
    } else if total > 0 && total as usize > length {
        total - 1
    } else {
        total
    }
}

/// # Safety
/// The list and reader must be valid for all indices below length.
#[no_mangle]
pub unsafe extern "C" fn tdesktop_blocked_peers_find(
    list: *const c_void,
    length: usize,
    id: u64,
    read: ReadRow,
) -> usize {
    (0..length)
        .find(|&index| unsafe { read(list, index, std::ptr::null_mut()) == id })
        .unwrap_or(length)
}

/// # Safety
/// Both lists and the reader must be valid for all indices below their lengths.
/// The reader writes the date when given a non-null output pointer.
#[no_mangle]
pub unsafe extern "C" fn tdesktop_blocked_peers_slices_equal(
    total: i32,
    list: *const c_void,
    length: usize,
    other_total: i32,
    other_list: *const c_void,
    other_length: usize,
    read: ReadRow,
) -> bool {
    total == other_total
        && length == other_length
        && (0..length).all(|index| {
            let (mut date, mut other_date) = (0, 0);
            let id = unsafe { read(list, index, &mut date) };
            let other_id = unsafe { read(other_list, index, &mut other_date) };
            id == other_id && date == other_date
        })
}
