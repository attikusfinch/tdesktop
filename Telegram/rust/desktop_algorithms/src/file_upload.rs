// This file is part of Telegram Desktop. See LEGAL for license information.

use std::ffi::c_void;

const MAX_SESSIONS: usize = 8;
const SESSION_LIMIT: i64 = 1024 * 1024;
const FAST_BYTES: i32 = 512 * 1024;
const FAST_MS: i64 = 1000;
const SLOW_MS: i64 = 8000;
const NORMALIZE_MS: i64 = 8000;

#[repr(C)]
pub struct PartLayout {
    size: i32,
    count: u16,
}

#[no_mangle]
pub extern "C" fn tdesktop_upload_part_layout(size: i64) -> PartLayout {
    let layout = |kib| {
        let part_size = kib * 1024;
        PartLayout {
            size: part_size,
            // Keep the historical ushort conversion before testing the count.
            count: ((i128::from(size) + i128::from(part_size) - 1) / i128::from(part_size)) as u16,
        }
    };
    for (kib, allowed) in [
        (32, size < 1024 * 1024),
        (64, size <= 32 * 1024 * 1024),
        (128, true),
        (256, true),
    ] {
        if allowed {
            let result = layout(kib);
            if result.count <= 4000 {
                return result;
            }
        }
    }
    layout(512)
}

#[repr(C)]
pub struct EntryState {
    sliced_count: usize,
    sliced_sent: u16,
    document_sent: u16,
    document_count: u16,
    sliced_waiting: u16,
    document_waiting: u16,
    preparing: bool,
}

impl EntryState {
    fn has_unsent(&self) -> bool {
        (self.sliced_sent as usize) < self.sliced_count || self.document_sent < self.document_count
    }
}

#[no_mangle]
pub unsafe extern "C" fn tdesktop_upload_next_entry(
    queue: *const c_void,
    count: usize,
    read: unsafe extern "C" fn(*const c_void, usize) -> EntryState,
) -> usize {
    for index in 0..count {
        // The caller keeps the queue intact for this synchronous scan.
        let entry = unsafe { read(queue, index) };
        if !entry.preparing && entry.has_unsent() {
            return index;
        }
    }
    count
}

#[no_mangle]
pub extern "C" fn tdesktop_upload_front_ready(entry: EntryState) -> bool {
    // Preparation is intentionally not a gate in the historical completion check.
    !entry.has_unsent() && entry.sliced_waiting == 0 && entry.document_waiting == 0
}

#[derive(Default)]
pub struct Sessions {
    bytes: [i32; MAX_SESSIONS],
    count: usize,
    fast: u32,
    latest_added: i64,
    latest_removed: i64,
}

#[repr(i32)]
pub enum Sample {
    Ignored,
    Fast,
    Slowish,
    Slow,
    Remove,
}

#[no_mangle]
pub extern "C" fn tdesktop_upload_sessions_new() -> *mut Sessions {
    Box::into_raw(Box::new(Sessions::default()))
}

#[no_mangle]
pub unsafe extern "C" fn tdesktop_upload_sessions_free(state: *mut Sessions) {
    drop(unsafe { Box::from_raw(state) });
}

#[no_mangle]
pub extern "C" fn tdesktop_upload_idle_count(state: &Sessions) -> i32 {
    if state.bytes[..state.count].iter().any(|&bytes| bytes != 0) {
        -1
    } else {
        state.count as i32
    }
}

#[no_mangle]
pub extern "C" fn tdesktop_upload_sessions_clear(state: &mut Sessions) {
    state.count = 0;
    state.fast = 0;
}

#[no_mangle]
pub extern "C" fn tdesktop_upload_reset_bytes(state: &mut Sessions) {
    state.bytes.fill(0);
}

#[repr(C)]
pub struct SessionChoice {
    index: i32,
    added: bool,
}

#[no_mangle]
pub extern "C" fn tdesktop_upload_choose_session(state: &mut Sessions, used: u32) -> SessionChoice {
    let count = state.count;
    let indices = || (0..count).filter(|&index| used & (1 << index) == 0);
    if let Some(index) = indices().find(|&index| state.bytes[index] == 0) {
        return SessionChoice {
            index: index as i32,
            added: false,
        };
    }
    if state.count < MAX_SESSIONS && state.fast.count_ones() as usize == state.count {
        let index = state.count;
        state.bytes[index] = 0;
        state.count += 1;
        state.fast = 0;
        return SessionChoice {
            index: index as i32,
            added: true,
        };
    }
    SessionChoice {
        index: indices()
            .min_by_key(|&index| state.bytes[index])
            .map_or(-1, |index| index as i32),
        added: false,
    }
}

#[no_mangle]
pub extern "C" fn tdesktop_upload_session_added(state: &mut Sessions, now: i64) {
    state.latest_added = now;
}

#[no_mangle]
pub extern "C" fn tdesktop_upload_part_fits(
    state: &Sessions,
    index: u8,
    bytes: i64,
    document: bool,
) -> bool {
    let total = i64::from(state.bytes[index as usize]) + bytes;
    total < SESSION_LIMIT || (document && total == SESSION_LIMIT)
}

#[no_mangle]
pub extern "C" fn tdesktop_upload_adjust_bytes(state: &mut Sessions, index: u8, delta: i32) -> i32 {
    let bytes = &mut state.bytes[index as usize];
    let queued = *bytes;
    *bytes += delta;
    queued
}

#[no_mangle]
pub extern "C" fn tdesktop_upload_mark_used(state: &Sessions, index: u8, used: u32) -> u32 {
    if state.bytes[index as usize] >= FAST_BYTES {
        used | (1 << index)
    } else {
        used
    }
}

#[no_mangle]
pub extern "C" fn tdesktop_upload_sample(
    state: &mut Sessions,
    index: u8,
    sent: i64,
    now: i64,
    total: i32,
) -> Sample {
    let duration = now - sent;
    if duration >= FAST_MS {
        state.fast = 0;
        if duration < SLOW_MS {
            Sample::Slowish
        } else if now - state.latest_removed >= NORMALIZE_MS && state.count > 1 {
            Sample::Remove
        } else {
            Sample::Slow
        }
    } else if sent > state.latest_added && total >= FAST_BYTES && state.fast & (1 << index) == 0 {
        state.fast |= 1 << index;
        Sample::Fast
    } else {
        Sample::Ignored
    }
}

#[no_mangle]
pub extern "C" fn tdesktop_upload_last_session(state: &Sessions) -> u8 {
    (state.count - 1) as u8
}

#[no_mangle]
pub extern "C" fn tdesktop_upload_pop_session(state: &mut Sessions) -> bool {
    if state.count <= 1 || state.bytes[state.count - 1] != 0 {
        return false;
    }
    state.count -= 1;
    state.fast &= !(1 << state.count);
    true
}

#[no_mangle]
pub extern "C" fn tdesktop_upload_session_removed(state: &mut Sessions, now: i64) {
    state.latest_removed = now;
}
