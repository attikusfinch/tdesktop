// This file is part of Telegram Desktop. For license and copyright information:
// https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL

use std::slice;

// Native buffers are aligned, initialized and exclusive for writes for the
// duration of each call. A zero-length buffer may be null. Tokens are never
// dereferenced, stored across calls, or passed to native callbacks.
fn index_of(items: &[usize], item: usize) -> usize {
    items
        .iter()
        .position(|&value| value == item)
        .unwrap_or(items.len())
}

#[no_mangle]
pub unsafe extern "C" fn tdesktop_saved_music_has_id(ids: *const u64, size: usize, id: u64) -> u8 {
    u8::from(size != 0 && slice::from_raw_parts(ids, size).contains(&id))
}

#[no_mangle]
pub unsafe extern "C" fn tdesktop_saved_music_remove_id(
    ids: *mut u64,
    size: usize,
    id: u64,
) -> usize {
    if size == 0 {
        return 0;
    }
    compact(slice::from_raw_parts_mut(ids, size), id)
}

fn compact<T: Copy + PartialEq>(items: &mut [T], item: T) -> usize {
    let mut end = 0;
    for index in 0..items.len() {
        let value = items[index];
        if value != item {
            items[end] = value;
            end += 1;
        }
    }
    end
}

#[no_mangle]
pub unsafe extern "C" fn tdesktop_saved_music_find(
    items: *const usize,
    size: usize,
    item: usize,
) -> usize {
    if size == 0 {
        return 0;
    }
    index_of(slice::from_raw_parts(items, size), item)
}

// Prepending requires one extra initialized slot supplied by the caller.
#[no_mangle]
pub unsafe extern "C" fn tdesktop_saved_music_edit(
    items: *mut usize,
    size: usize,
    item: usize,
    prepend: u8,
    total: *mut i32,
) -> usize {
    let prepend = prepend != 0;
    let start = prepend as usize;
    let capacity = size + start;
    if capacity == 0 {
        return 0;
    }
    let items = slice::from_raw_parts_mut(items, capacity);
    let end = compact(&mut items[..size], item) + start;
    if prepend {
        items.copy_within(..end - 1, 1);
        items[0] = item;
    }
    if *total >= 0 {
        *total =
            (i64::from(*total) + end as i64 - size as i64).clamp(0, i64::from(i32::MAX)) as i32;
    }
    end
}

#[no_mangle]
pub unsafe extern "C" fn tdesktop_saved_music_reorder(
    items: *mut usize,
    size: usize,
    from: i32,
    to: i32,
    after: *mut usize,
) -> u8 {
    let (from, to) = (from as usize, to as usize);
    if from >= size || to >= size || from == to {
        return 0;
    }
    let items = slice::from_raw_parts_mut(items, size);
    if from < to {
        items[from..=to].rotate_left(1);
    } else {
        items[to..=from].rotate_right(1);
    }
    *after = to.checked_sub(1).map_or(0, |index| items[index]);
    1
}

#[no_mangle]
pub extern "C" fn tdesktop_saved_music_count(total: i32) -> i32 {
    total.max(0)
}

#[no_mangle]
pub extern "C" fn tdesktop_saved_music_count_known(total: i32) -> u8 {
    u8::from(total >= 0)
}

#[no_mangle]
pub extern "C" fn tdesktop_saved_music_load_before_save(size: usize, loaded: u8) -> u8 {
    u8::from(size == 0 && loaded == 0)
}

#[no_mangle]
pub extern "C" fn tdesktop_saved_music_cancel_page(reload: u8, reloading: u8) -> u8 {
    u8::from(reload != 0 && reloading == 0)
}

#[no_mangle]
pub extern "C" fn tdesktop_saved_music_page_offset(
    reload: u8,
    loaded: u8,
    pending: u8,
    size: usize,
) -> i32 {
    if pending != 0 || (reload == 0 && loaded != 0) {
        -1
    } else if reload != 0 {
        0
    } else {
        size as i32
    }
}

#[no_mangle]
pub extern "C" fn tdesktop_saved_music_page_total(reported: i32, received: usize) -> i32 {
    reported.max(received as i32)
}

#[no_mangle]
pub extern "C" fn tdesktop_saved_music_page_loaded(total: i32, received: usize, size: usize) -> u8 {
    u8::from(received == 0 || total as usize == size)
}

#[repr(C)]
pub struct SavedMusicWindow {
    start: usize,
    length: usize,
    skipped_before: i32,
    skipped_after: i32,
    load_more: u8,
}

#[no_mangle]
pub unsafe extern "C" fn tdesktop_saved_music_window(
    items: *const usize,
    size: usize,
    anchor: usize,
    count: i32,
    limit: i32,
    out: *mut SavedMusicWindow,
) {
    let found = tdesktop_saved_music_find(items, size, anchor);
    let index = if found == size { 0 } else { found };
    let remaining = size - index;
    let limit = limit.max(0) as usize;
    let start = index - index.min(limit);
    let length = index - start + remaining.min(limit);
    out.write(SavedMusicWindow {
        start,
        length,
        skipped_before: (i64::from(count) - start as i64 - length as i64) as i32,
        skipped_after: start as i32,
        load_more: u8::from(remaining < limit),
    });
}
