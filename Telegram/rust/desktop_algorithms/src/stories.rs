// This file is part of Telegram Desktop.
// For license and copyright information see https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL.

use std::{cmp::Reverse, collections::HashSet, slice};

#[repr(C)]
pub struct StoryWindow {
    begin: usize,
    end: usize,
    load_more: u8,
}

#[repr(C)]
pub struct SourceOrder {
    peer_id: u64,
    last: i32,
    flags: u32,
    input_index: usize,
}

const PREMIUM: u32 = 1;
const UNREAD: u32 = 2;

// The private ABI requires valid, disjoint buffers for the call.
unsafe fn input_slice<'a>(ids: *const i32, size: usize) -> &'a [i32] {
    if size == 0 {
        &[]
    } else {
        unsafe { slice::from_raw_parts(ids, size) }
    }
}

#[unsafe(no_mangle)]
pub unsafe extern "C" fn tg_stories_pinned_order(
    list: *const i32,
    list_size: usize,
    pinned: *const i32,
    pinned_size: usize,
    output: *mut i32,
) -> usize {
    let list = unsafe { input_slice(list, list_size) };
    let pinned = unsafe { input_slice(pinned, pinned_size) };
    let pinned_ids: HashSet<i32> = pinned.iter().copied().collect();
    let ids = pinned
        .iter()
        .chain(list.iter().filter(|id| !pinned_ids.contains(*id)));
    let mut written = 0;
    for &id in ids {
        unsafe { output.add(written).write(id) };
        written += 1;
    }
    written
}

#[unsafe(no_mangle)]
pub unsafe extern "C" fn tg_stories_window(
    ids: *const i32,
    size: usize,
    around: i32,
    limit: usize,
    output: *mut StoryWindow,
) {
    let ids = unsafe { input_slice(ids, size) };
    let anchor = ids.iter().position(|&id| id == around).unwrap_or(0);
    let remaining = size - anchor;
    unsafe {
        output.write(StoryWindow {
            begin: anchor.saturating_sub(limit),
            end: anchor + remaining.min(limit),
            load_more: u8::from(remaining < limit),
        });
    }
}

#[unsafe(no_mangle)]
pub unsafe extern "C" fn tg_stories_sort_sources(
    rows: *mut SourceOrder,
    size: usize,
    own_peer: u64,
    service_peer: u64,
) {
    if size < 2 {
        return;
    }
    let rows = unsafe { slice::from_raw_parts_mut(rows, size) };
    rows.sort_by_key(|row| {
        let key = i64::from(row.last)
            + (i64::from(row.flags & PREMIUM != 0) << 47)
            + (i64::from(row.peer_id == service_peer) << 47)
            + (i64::from(row.flags & UNREAD != 0) << 49)
            + (i64::from(row.peer_id == own_peer) << 50);
        Reverse((key, row.peer_id))
    });
}

#[unsafe(no_mangle)]
pub extern "C" fn tg_stories_read_till(previous: i32, incoming: i32) -> i32 {
    previous.max(incoming)
}

#[unsafe(no_mangle)]
pub extern "C" fn tg_stories_expired(expires: i32, now: i32) -> u8 {
    u8::from(expires <= now)
}
