// This file is part of Telegram Desktop.
// For license and copyright information please follow this link:
// https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL

use std::ffi::c_void;
use std::slice;

type Document = *mut c_void;

fn find(items: &[Document], document: *const c_void) -> isize {
    items
        .iter()
        .position(|item| std::ptr::eq((*item).cast_const(), document))
        .map_or(-1, |index| index as isize)
}

#[no_mangle]
pub unsafe extern "C" fn tg_sticker_lists_find(
    items: *const Document,
    size: isize,
    document: *const c_void,
) -> isize {
    if size <= 0 {
        return -1;
    }
    // The caller owns a contiguous array of size initialized document pointers.
    find(
        unsafe { slice::from_raw_parts(items, size as usize) },
        document,
    )
}

#[no_mangle]
pub unsafe extern "C" fn tg_sticker_lists_promote(
    items: *mut Document,
    size: isize,
    document: *const c_void,
) -> isize {
    if size <= 0 {
        return -1;
    }
    // The caller provides exclusive access to the array for this call.
    let items = unsafe { slice::from_raw_parts_mut(items, size as usize) };
    let index = find(items, document);
    if index > 0 {
        items[..=index as usize].rotate_right(1);
    }
    index
}

#[repr(i32)]
pub enum RecentDates {
    Keep = 0,
    Prepend = 1,
    Move = 2,
    Request = 3,
    Invalid = 4,
}

#[no_mangle]
pub unsafe extern "C" fn tg_sticker_lists_recent_plan(
    items: *const Document,
    size: isize,
    document: *const c_void,
    dates: isize,
    date_action: *mut RecentDates,
) -> isize {
    let index = unsafe { tg_sticker_lists_find(items, size, document) };
    let action = match index {
        0 => RecentDates::Keep,
        i if i > 0 && dates == 0 => RecentDates::Request,
        i if i > 0 && dates == size => RecentDates::Move,
        i if i > 0 => RecentDates::Invalid,
        _ if dates == size => RecentDates::Prepend,
        _ => RecentDates::Keep,
    };
    // The caller supplies an aligned, writable enum slot.
    unsafe { date_action.write(action) };
    index
}

#[no_mangle]
pub extern "C" fn tg_sticker_lists_capped_size(size: isize, limit: i32) -> isize {
    // Favorites and saved GIFs evict at most one item per insertion.
    if size > 0 && size > limit as isize {
        size - 1
    } else {
        size
    }
}

#[no_mangle]
pub extern "C" fn tg_sticker_lists_legacy_size(
    cloud_size: isize,
    legacy_size: isize,
    removed_index: isize,
    limit: i32,
) -> isize {
    let remaining = legacy_size - if removed_index >= 0 { 1 } else { 0 };
    let available = (limit as isize).saturating_sub(cloud_size).max(0);
    remaining.min(available)
}
