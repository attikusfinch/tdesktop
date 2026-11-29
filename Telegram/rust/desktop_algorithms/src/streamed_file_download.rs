/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
const REQUEST_LIMIT: i32 = 32;

pub struct State {
    part_size: i64,
    part_count: usize,
    saved: Vec<u64>,
    next_index: usize,
    requested: i32,
    saved_count: usize,
}

impl State {
    fn index(&self, offset: i64) -> usize {
        let index = (offset / self.part_size) as usize;
        assert!(index < self.part_count);
        index
    }

    fn is_saved(&self, index: usize) -> bool {
        self.saved[index / 64] & (1 << (index % 64)) != 0
    }
}

#[no_mangle]
pub extern "C" fn tg_streamed_file_download_new(size: i64, part_size: i64) -> *mut State {
    let part_count = ((size + part_size - 1) / part_size) as i32 as usize;
    Box::into_raw(Box::new(State {
        part_size,
        part_count,
        saved: vec![0; part_count / 64 + usize::from(part_count % 64 != 0)],
        next_index: 0,
        requested: 0,
        saved_count: 0,
    }))
}

#[no_mangle]
pub unsafe extern "C" fn tg_streamed_file_download_drop(state: *mut State) {
    drop(Box::from_raw(state));
}

#[no_mangle]
pub extern "C" fn tg_streamed_file_download_next_offset(state: &mut State) -> i64 {
    if state.requested >= REQUEST_LIMIT {
        return -1;
    }
    while state.next_index < state.part_count {
        let index = state.next_index;
        state.next_index += 1;
        if !state.is_saved(index) {
            return index as i64 * state.part_size;
        }
    }
    -1
}

#[no_mangle]
pub extern "C" fn tg_streamed_file_download_requested(state: &mut State) {
    // The caller records the request after handing it to the reader.
    state.requested += 1;
}

#[no_mangle]
pub extern "C" fn tg_streamed_file_download_is_saved(state: &State, offset: i64) -> bool {
    state.is_saved(state.index(offset))
}

#[no_mangle]
pub extern "C" fn tg_streamed_file_download_mark_saved(state: &mut State, offset: i64) -> bool {
    let index = state.index(offset);
    if state.is_saved(index) {
        return false;
    }
    state.saved[index / 64] |= 1 << (index % 64);
    state.saved_count += 1;
    if index < state.next_index {
        state.requested -= 1;
    }
    true
}

#[no_mangle]
pub extern "C" fn tg_streamed_file_download_complete(state: &State) -> bool {
    state.saved_count == state.part_count
}

#[no_mangle]
pub extern "C" fn tg_streamed_file_download_cancel(state: &mut State) {
    state.requested = 0;
    state.next_index = 0;
}
