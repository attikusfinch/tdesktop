/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#[derive(PartialEq)]
enum LocalStatus {
    NotTried,
    NotFound,
    Loading,
    Loaded,
}

pub struct State {
    local: LocalStatus,
    local_only: bool,
    auto_loading: bool,
    skipped_bytes: i64,
}

#[repr(i32)]
pub enum LocalAction {
    Skip,
    Wait,
    Lookup,
    Bypass,
}

#[repr(i32)]
pub enum CacheResult {
    Miss,
    Resume,
    Complete,
    CompletePartial,
}

#[repr(i32)]
pub enum PartAction {
    Append,
    FillGap,
    Overwrite,
}

#[no_mangle]
pub extern "C" fn tdesktop_file_download_new(auto_loading: bool, local_only: bool) -> *mut State {
    Box::into_raw(Box::new(State {
        local: LocalStatus::NotTried,
        local_only,
        auto_loading,
        skipped_bytes: 0,
    }))
}

#[no_mangle]
pub unsafe extern "C" fn tdesktop_file_download_drop(state: *mut State) {
    drop(unsafe { Box::from_raw(state) });
}

#[no_mangle]
pub extern "C" fn tdesktop_file_download_started(offset: i64) -> bool {
    offset > 0
}

// The C++ owner passes its live state only from the loader thread. No
// borrow survives a call into Qt or a notification.
#[no_mangle]
pub unsafe extern "C" fn tdesktop_file_download_auto_loading(state: &State) -> bool {
    state.auto_loading
}

#[no_mangle]
pub extern "C" fn tdesktop_file_download_can_increase(
    load_size: i64,
    full_size: i64,
    size: i64,
) -> bool {
    size > load_size && size <= full_size
}

#[no_mangle]
pub unsafe extern "C" fn tdesktop_file_download_set_auto_loading(
    state: &mut State,
    auto_loading: bool,
) {
    state.auto_loading = auto_loading;
}

#[no_mangle]
pub unsafe extern "C" fn tdesktop_file_download_permit_cloud(state: &mut State) {
    state.local_only = false;
}

#[no_mangle]
pub unsafe extern "C" fn tdesktop_file_download_local_only(state: &State) -> bool {
    state.local_only
}

#[no_mangle]
pub unsafe extern "C" fn tdesktop_file_download_loading_local(state: &State) -> bool {
    state.local == LocalStatus::Loading
}

#[no_mangle]
pub unsafe extern "C" fn tdesktop_file_download_cache_missed(state: &State) -> bool {
    state.local == LocalStatus::NotFound
}

#[no_mangle]
pub unsafe extern "C" fn tdesktop_file_download_local_action(
    state: &State,
    to_cache: bool,
) -> LocalAction {
    match state.local {
        LocalStatus::Loading => LocalAction::Wait,
        LocalStatus::NotTried if to_cache => LocalAction::Lookup,
        LocalStatus::NotTried => LocalAction::Bypass,
        _ => LocalAction::Skip,
    }
}

#[no_mangle]
pub unsafe extern "C" fn tdesktop_file_download_wait_local(
    state: &mut State,
    pending: bool,
    finished: bool,
) -> bool {
    if state.local != LocalStatus::NotTried {
        return finished;
    }
    state.local = if pending {
        LocalStatus::Loading
    } else {
        LocalStatus::NotFound
    };
    pending
}

#[no_mangle]
pub unsafe extern "C" fn tdesktop_file_download_cache_result(
    state: &mut State,
    size: i64,
    partial: bool,
    load_size: i64,
) -> CacheResult {
    if size == 0 {
        state.local = LocalStatus::NotFound;
        CacheResult::Miss
    } else if partial && size - 8 < load_size {
        state.local = LocalStatus::NotFound;
        CacheResult::Resume
    } else if partial {
        CacheResult::CompletePartial
    } else {
        CacheResult::Complete
    }
}

#[no_mangle]
pub unsafe extern "C" fn tdesktop_file_download_loaded(state: &mut State) {
    state.local = LocalStatus::Loaded;
}

#[no_mangle]
pub extern "C" fn tdesktop_file_download_progress(offset: i64, load_size: i64) -> f64 {
    (offset as f64 / load_size as f64).clamp(0., 1.)
}

#[no_mangle]
pub extern "C" fn tdesktop_file_download_open_for_stream(
    has_name: bool,
    file_only: bool,
    open: bool,
) -> bool {
    has_name && file_only && !open
}

#[no_mangle]
pub extern "C" fn tdesktop_file_download_write_cached_file(has_name: bool, to_cache: bool) -> bool {
    has_name && to_cache
}

#[no_mangle]
pub extern "C" fn tdesktop_file_download_store_cache(
    to_cache: bool,
    size: i64,
    limit: i64,
    has_key: bool,
) -> bool {
    to_cache && size <= limit && has_key
}

#[no_mangle]
pub extern "C" fn tdesktop_file_download_partial(size: i64, full_size: i64) -> bool {
    full_size != 0 && size != full_size
}

#[no_mangle]
pub unsafe extern "C" fn tdesktop_file_download_part(
    state: &mut State,
    size: i64,
    offset: i64,
    count: i64,
) -> PartAction {
    use std::cmp::Ordering;
    match offset.cmp(&size) {
        Ordering::Less => {
            state.skipped_bytes = state.skipped_bytes.wrapping_sub(count);
            PartAction::Overwrite
        }
        Ordering::Greater => {
            state.skipped_bytes = state.skipped_bytes.wrapping_add(offset.wrapping_sub(size));
            PartAction::FillGap
        }
        Ordering::Equal => PartAction::Append,
    }
}

#[no_mangle]
pub unsafe extern "C" fn tdesktop_file_download_offset(state: &State, size: i64) -> i64 {
    size.wrapping_sub(state.skipped_bytes)
}

#[no_mangle]
pub unsafe extern "C" fn tdesktop_file_download_complete(state: &State) -> bool {
    state.skipped_bytes == 0
}
