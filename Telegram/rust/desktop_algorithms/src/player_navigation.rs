/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
use std::slice;

const REMEMBER_SHUFFLED_ITEMS: i32 = 16;
type Draw = extern "C" fn(i32) -> i32;

#[repr(C)]
pub struct PlaylistMove {
    unwrapped: i32,
    index: i32,
}

#[no_mangle]
pub extern "C" fn tdesktop_player_playlist_move(
    index: i32,
    delta: i32,
    reverse: bool,
    complete_size: i32,
) -> PlaylistMove {
    let unwrapped = index + if reverse { -delta } else { delta };
    let index = if complete_size == 0 {
        unwrapped
    } else {
        (unwrapped + complete_size) % complete_size
    };
    PlaylistMove { unwrapped, index }
}

#[no_mangle]
pub extern "C" fn tdesktop_player_playlist_fallback(
    unwrapped: i32,
    size: i32,
    at_start: bool,
    at_end: bool,
) -> i32 {
    if unwrapped < 0 && at_end {
        size - 1
    } else if unwrapped > 0 && at_start {
        0
    } else {
        -1
    }
}

#[no_mangle]
pub extern "C" fn tdesktop_player_playlist_available(
    index: i32,
    size: i32,
    delta: i32,
    reverse: bool,
) -> bool {
    if (delta < 0) != reverse {
        index > 0
    } else {
        index + 1 < size
    }
}

#[derive(Default)]
pub struct Shuffle {
    unplayed: Vec<i64>,
    played: Vec<i64>,
    index: i32,
}

fn remove_first(ids: &mut Vec<i64>, id: i64) -> Option<usize> {
    let position = ids.iter().position(|&candidate| candidate == id)?;
    ids.remove(position);
    Some(position)
}

impl Shuffle {
    fn recycle(&mut self, delta: i32, playlist_size: i32) {
        let count = ((self.played.len() / 2) as i32).max(playlist_size - REMEMBER_SHUFFLED_ITEMS);
        if delta < 0 {
            let start = self.played.len() - count as usize;
            self.unplayed.extend(self.played.drain(start..));
        } else {
            self.unplayed.extend(self.played.drain(..count as usize));
            self.index -= count;
        }
    }

    fn ensure_move(&mut self, delta: i32, playlist_size: i32, draw: Draw) {
        if delta < 0 {
            if self.index > 0 {
                return;
            }
            if self.unplayed.len() < 2 {
                self.recycle(delta, playlist_size);
            }
            if self.unplayed.is_empty() {
                return;
            }
            let choice = draw(self.unplayed.len() as i32) as usize;
            self.played.insert(0, self.unplayed[choice]);
            self.unplayed.remove(choice);
            self.index += 1;
            if self.unplayed.is_empty() && self.played.len() > 1 {
                self.unplayed.push(*self.played.last().unwrap());
                let _ = self.played.pop();
            }
        } else if (self.index + 1) as usize >= self.played.len() && self.unplayed.len() < 2 {
            self.recycle(delta, playlist_size);
        }
    }

    fn move_to(
        &mut self,
        current: i64,
        delta: i32,
        repeat_all: bool,
        playlist_size: i32,
        draw: Draw,
    ) -> Option<i64> {
        if current != 0 && self.index as usize == self.played.len() {
            self.played.push(current);
            let _ = remove_first(&mut self.unplayed, current);
        }
        if repeat_all {
            self.ensure_move(delta, playlist_size, draw);
        }
        if self.unplayed.is_empty() && (self.index + 1) as usize == self.played.len() {
            self.unplayed.push(*self.played.last().unwrap());
            let _ = self.played.pop();
        }
        if delta < 0 {
            if self.index <= 0 {
                return None;
            }
            self.index -= 1;
            return Some(self.played[self.index as usize]);
        }
        if ((self.index + 1) as usize) < self.played.len() {
            self.index += 1;
            return Some(self.played[self.index as usize]);
        }
        if self.unplayed.is_empty() || self.unplayed.as_slice() == [current] {
            return None;
        }
        if (self.index as usize) < self.played.len() {
            self.index += 1;
        }
        let choice = draw(self.unplayed.len() as i32) as usize;
        Some(self.unplayed[choice])
    }
}

#[no_mangle]
pub extern "C" fn tdesktop_player_shuffle_new() -> *mut Shuffle {
    Box::into_raw(Box::new(Shuffle::default()))
}

#[no_mangle]
pub unsafe extern "C" fn tdesktop_player_shuffle_free(state: *mut Shuffle) {
    drop(unsafe { Box::from_raw(state) });
}

#[no_mangle]
pub unsafe extern "C" fn tdesktop_player_shuffle_reset(
    state: &mut Shuffle,
    ids: *const i64,
    count: usize,
) {
    state.played.clear();
    state.index = 0;
    unsafe { tdesktop_player_shuffle_replace_unplayed(state, ids, count) };
}

#[no_mangle]
pub unsafe extern "C" fn tdesktop_player_shuffle_replace_unplayed(
    state: &mut Shuffle,
    ids: *const i64,
    count: usize,
) {
    state.unplayed.clear();
    unsafe { tdesktop_player_shuffle_append(state, ids, count) };
}

#[no_mangle]
pub unsafe extern "C" fn tdesktop_player_shuffle_append(
    state: &mut Shuffle,
    ids: *const i64,
    count: usize,
) {
    if count != 0 {
        state
            .unplayed
            .extend_from_slice(unsafe { slice::from_raw_parts(ids, count) });
    }
}

#[no_mangle]
pub extern "C" fn tdesktop_player_shuffle_remove(state: &mut Shuffle, id: i64) {
    let _ = remove_first(&mut state.unplayed, id);
    if let Some(index) = remove_first(&mut state.played, id) {
        if state.index as usize > index {
            state.index -= 1;
        }
    }
}

#[no_mangle]
pub extern "C" fn tdesktop_player_shuffle_matches(state: &Shuffle, current: i64) -> bool {
    state.played.get(state.index as usize).map_or_else(
        || state.unplayed.contains(&current),
        |&played| played == current,
    )
}

#[no_mangle]
pub extern "C" fn tdesktop_player_shuffle_available(
    state: &Shuffle,
    delta: i32,
    current: i64,
) -> bool {
    if delta < 0 {
        state.index > 0
    } else {
        ((state.index + 1) as usize) < state.played.len()
            || (!state.unplayed.is_empty() && state.unplayed.as_slice() != [current])
    }
}

#[no_mangle]
pub extern "C" fn tdesktop_player_shuffle_move(
    state: &mut Shuffle,
    current: i64,
    delta: i32,
    repeat_all: bool,
    playlist_size: i32,
    draw: Draw,
    target: &mut i64,
) -> bool {
    let Some(id) = state.move_to(current, delta, repeat_all, playlist_size, draw) else {
        return false;
    };
    *target = id;
    true
}
