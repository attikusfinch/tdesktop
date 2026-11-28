/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
use std::{ffi::c_void, slice};

const SHUFFLE_PLAYLIST_LIMIT: usize = 10_000;
const REMEMBER_SHUFFLED_ITEMS: i32 = 16;
type Draw = extern "C" fn(i32) -> i32;

#[repr(i32)]
pub enum PlaylistRefresh {
    Keep,
    Reload,
    CheckDistance,
}

#[no_mangle]
pub extern "C" fn tdesktop_player_playlist_refresh(
    has_key: bool,
    has_slice: bool,
    matches_request: bool,
    slice_matches_request: bool,
) -> PlaylistRefresh {
    if !has_key {
        if has_slice {
            PlaylistRefresh::Reload
        } else {
            PlaylistRefresh::Keep
        }
    } else if !has_slice {
        PlaylistRefresh::Reload
    } else if matches_request {
        PlaylistRefresh::Keep
    } else if slice_matches_request {
        PlaylistRefresh::CheckDistance
    } else {
        PlaylistRefresh::Reload
    }
}

#[no_mangle]
pub extern "C" fn tdesktop_player_playlist_distance_valid(distance: i32) -> bool {
    // Refresh when the current key is this far from the requested center.
    distance.unsigned_abs() < 28
}

#[repr(i32)]
pub enum PlaylistViewer {
    Merged,
    Scheduled,
    SavedMusic,
}

#[no_mangle]
pub extern "C" fn tdesktop_player_playlist_viewer(
    topic: i64,
    scheduled_topic: i64,
    saved_music_topic: i64,
) -> PlaylistViewer {
    if topic == scheduled_topic {
        PlaylistViewer::Scheduled
    } else if topic == saved_music_topic {
        PlaylistViewer::SavedMusic
    } else {
        PlaylistViewer::Merged
    }
}

#[no_mangle]
pub extern "C" fn tdesktop_player_playlist_opposite_anchor(
    at_start: bool,
    migrated: bool,
    server_max_id: i64,
) -> i64 {
    if at_start {
        server_max_id - 1
    } else if migrated {
        1 - server_max_id
    } else {
        1
    }
}

#[repr(i32)]
pub enum PlaylistModeChange {
    Refresh,
    ValidateShuffle,
    ClearShuffle,
    Keep,
}

#[no_mangle]
pub extern "C" fn tdesktop_player_playlist_mode_change(
    repeat_changed: bool,
    mode: i32,
) -> PlaylistModeChange {
    // The media mode discriminants are checked at the C++ call sites.
    if repeat_changed {
        if tdesktop_player_repeat_all(mode) {
            PlaylistModeChange::Refresh
        } else {
            PlaylistModeChange::Keep
        }
    } else if tdesktop_player_order_shuffle(mode) {
        PlaylistModeChange::ValidateShuffle
    } else {
        PlaylistModeChange::ClearShuffle
    }
}

#[no_mangle]
pub extern "C" fn tdesktop_player_playlist_same_domain(
    left: *const c_void,
    right: *const c_void,
    equal: extern "C" fn(*const c_void, *const c_void, i32) -> bool,
) -> bool {
    (0..4).all(|field| equal(left, right, field))
}

#[no_mangle]
pub extern "C" fn tdesktop_player_playlist_universal_id(
    id: i64,
    current_peer: bool,
    server_max_id: i64,
) -> i64 {
    if current_peer {
        id
    } else {
        id - server_max_id
    }
}

#[no_mangle]
pub extern "C" fn tdesktop_player_playlist_key_topic(
    item: *const c_void,
    data: *const c_void,
    matches: extern "C" fn(*const c_void, i32) -> bool,
    read_topic: extern "C" fn(*const c_void) -> i64,
    scheduled_topic: i64,
    saved_music_topic: i64,
) -> i64 {
    if matches(item, 0) {
        scheduled_topic
    } else if matches(item, 1) {
        saved_music_topic
    } else {
        read_topic(data)
    }
}

#[no_mangle]
pub extern "C" fn tdesktop_player_playlist_other_valid(
    has_key: bool,
    has_slice: bool,
    matches_request: bool,
) -> bool {
    if has_key {
        has_slice && matches_request
    } else {
        !has_slice
    }
}

#[no_mangle]
pub extern "C" fn tdesktop_player_playlist_has_opposite_edge(
    slice: *const c_void,
    at_edge: extern "C" fn(*const c_void, bool) -> bool,
) -> bool {
    if !at_edge(slice, true) && !at_edge(slice, false) {
        return false;
    }
    if at_edge(slice, true) {
        return tdesktop_player_playlist_opposite_edge(true, at_edge(slice, false)) != 0;
    }
    true
}

#[no_mangle]
pub extern "C" fn tdesktop_player_repeat_all(mode: i32) -> bool {
    mode == 2
}

#[no_mangle]
pub extern "C" fn tdesktop_player_repeat_current(mode: i32) -> bool {
    mode == 1
}

#[no_mangle]
pub extern "C" fn tdesktop_player_order_shuffle(mode: i32) -> bool {
    mode == 2
}

#[no_mangle]
pub extern "C" fn tdesktop_player_order_reverse(mode: i32) -> bool {
    mode == 1
}

#[no_mangle]
pub extern "C" fn tdesktop_player_autoplay_advance(
    disabled: bool,
    context: *const c_void,
    advance: extern "C" fn(*const c_void) -> bool,
) -> bool {
    !disabled && advance(context)
}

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
pub extern "C" fn tdesktop_player_playlist_moves_toward_start(delta: i32, reverse: bool) -> bool {
    (delta < 0) != reverse
}

#[no_mangle]
pub extern "C" fn tdesktop_player_playlist_available(
    index: i32,
    size: i32,
    delta: i32,
    reverse: bool,
) -> bool {
    if tdesktop_player_playlist_moves_toward_start(delta, reverse) {
        index > 0
    } else {
        index + 1 < size
    }
}

#[no_mangle]
pub extern "C" fn tdesktop_player_playlist_opposite_edge(at_start: bool, at_end: bool) -> i32 {
    match (at_start, at_end) {
        (true, false) => 1,
        (false, true) => -1,
        _ => 0,
    }
}

#[repr(C)]
pub struct PageId {
    id: i64,
    current_peer: bool,
}

#[derive(Default)]
pub struct Shuffle {
    playlist: Vec<i64>,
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
pub extern "C" fn tdesktop_player_shuffle_clear(state: &mut Shuffle) {
    state.playlist.clear();
    state.unplayed.clear();
    state.played.clear();
    state.index = 0;
}

#[repr(i32)]
pub enum ShuffleRecenter {
    Keep,
    Restart,
    Reload,
}

#[no_mangle]
pub extern "C" fn tdesktop_player_shuffle_recenter(
    state: &mut Shuffle,
    current: i64,
) -> ShuffleRecenter {
    let matches = state.played.get(state.index as usize).map_or_else(
        || state.unplayed.contains(&current),
        |&played| played == current,
    );
    if matches {
        return ShuffleRecenter::Keep;
    }
    if state.playlist.contains(&current) {
        state.played.clear();
        state.index = 0;
        state.unplayed.clone_from(&state.playlist);
        ShuffleRecenter::Restart
    } else {
        tdesktop_player_shuffle_clear(state);
        ShuffleRecenter::Reload
    }
}

#[repr(C)]
pub struct ShuffleLoad {
    anchor: i64,
    read_scheduled: bool,
}

#[no_mangle]
pub extern "C" fn tdesktop_player_shuffle_plan_load(
    state: &Shuffle,
    scheduled: bool,
    scheduled_count: i32,
    server_max_id: i64,
) -> ShuffleLoad {
    if scheduled {
        ShuffleLoad {
            anchor: 0,
            read_scheduled: scheduled_count > 0 && state.playlist.is_empty(),
        }
    } else {
        ShuffleLoad {
            anchor: state.playlist.last().copied().unwrap_or(server_max_id - 1),
            read_scheduled: false,
        }
    }
}

#[no_mangle]
pub unsafe extern "C" fn tdesktop_player_shuffle_load_scheduled(
    state: &mut Shuffle,
    ids: *const i64,
    count: usize,
) {
    state.playlist.clear();
    state
        .playlist
        .extend_from_slice(unsafe { slice::from_raw_parts(ids, count) });
    state.unplayed.clone_from(&state.playlist);
}

#[no_mangle]
pub unsafe extern "C" fn tdesktop_player_shuffle_append_page(
    state: &mut Shuffle,
    ids: *const PageId,
    count: usize,
    server_max_id: i64,
    at_start: bool,
) -> bool {
    if count != 0 {
        let ids = unsafe { slice::from_raw_parts(ids, count) };
        for entry in ids.iter().rev() {
            let id =
                tdesktop_player_playlist_universal_id(entry.id, entry.current_peer, server_max_id);
            if state.playlist.last().map_or(true, |&last| last > id) {
                state.playlist.push(id);
                state.unplayed.push(id);
            }
        }
    }
    at_start || state.playlist.len() >= SHUFFLE_PLAYLIST_LIMIT
}

#[no_mangle]
pub extern "C" fn tdesktop_player_shuffle_remove(state: &mut Shuffle, id: i64) {
    let _ = remove_first(&mut state.playlist, id);
    let _ = remove_first(&mut state.unplayed, id);
    if let Some(index) = remove_first(&mut state.played, id) {
        if state.index as usize > index {
            state.index -= 1;
        }
    }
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
    draw: Draw,
    target: &mut i64,
) -> bool {
    let playlist_size = state.playlist.len() as i32;
    let Some(id) = state.move_to(current, delta, repeat_all, playlist_size, draw) else {
        return false;
    };
    *target = id;
    true
}
