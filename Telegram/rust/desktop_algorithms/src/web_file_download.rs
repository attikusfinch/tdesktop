/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
use std::collections::{BTreeMap, VecDeque};

const MAX_QUERIES: usize = 8;
const MAX_REDIRECTS: u8 = 5;
const MAX_STREAM_SIZE: i64 = 4000 * 1024 * 1024;
const RESET_TIMEOUT_MS: i32 = 200;

// Worker-thread policy. Qt retains URL and reply identity and owns all bytes.
// Zero is reserved for "no next request"; loader IDs start at one.
#[derive(Default)]
pub struct State {
    current: VecDeque<i32>,
    previous: VecDeque<i32>,
    redirects: BTreeMap<i32, u8>,
}

impl State {
    fn next(&mut self) -> i32 {
        if self.redirects.len() >= MAX_QUERIES {
            return 0;
        }
        let Some(id) = self
            .current
            .pop_front()
            .or_else(|| self.previous.pop_front())
        else {
            return 0;
        };
        // The original sends even if emplace finds this ID already active.
        self.redirects.entry(id).or_insert(MAX_REDIRECTS);
        id
    }
}

#[repr(C)]
pub struct Enqueue {
    // Positive only when Qt should arm its inactive timer.
    timeout_ms: i32,
    next: i32,
}

#[repr(i32)]
pub enum Response {
    Ignore,
    Redirect,
    BadStatus,
    BadSize,
    Read,
}

#[repr(C)]
pub struct Progress {
    response: Response,
    total: i64,
}

#[repr(i32)]
pub enum Redirect {
    Invalid,
    Exhausted,
    Follow,
}

#[repr(i32)]
pub enum Delivery {
    TooLarge,
    Progress,
    Finished,
    ProgressAndFinished,
}

#[no_mangle]
pub extern "C" fn tdesktop_web_download_new() -> *mut State {
    Box::into_raw(Box::new(State::default()))
}

#[no_mangle]
pub unsafe extern "C" fn tdesktop_web_download_drop(state: *mut State) {
    drop(unsafe { Box::from_raw(state) });
}

// Timeout values -1 and 0 mean reject and duplicate respectively.
#[no_mangle]
pub unsafe extern "C" fn tdesktop_web_download_enqueue(
    state: &mut State,
    id: i32,
    valid_url: bool,
) -> Enqueue {
    if state.current.contains(&id) {
        return Enqueue {
            timeout_ms: 0,
            next: 0,
        };
    }
    if !valid_url {
        return Enqueue {
            timeout_ms: -1,
            next: 0,
        };
    }
    state.previous.retain(|&entry| entry != id);
    state.current.push_back(id);
    Enqueue {
        timeout_ms: RESET_TIMEOUT_MS,
        next: state.next(),
    }
}

#[no_mangle]
pub unsafe extern "C" fn tdesktop_web_download_reset(state: &mut State) {
    state.current.append(&mut state.previous);
    std::mem::swap(&mut state.current, &mut state.previous);
}

#[no_mangle]
pub unsafe extern "C" fn tdesktop_web_download_remove(
    state: &mut State,
    id: i32,
    cancel: bool,
) -> i32 {
    if cancel {
        state.current.retain(|&entry| entry != id);
        state.previous.retain(|&entry| entry != id);
    }
    if state.redirects.remove(&id).is_some() {
        state.next()
    } else {
        0
    }
}

#[no_mangle]
pub extern "C" fn tdesktop_web_download_progress(
    status: i32,
    ready: i64,
    total: i64,
    has_original: bool,
    original: i64,
    tracked: bool,
) -> Progress {
    let total = ready.max(if total <= 0 && has_original {
        original
    } else {
        total
    });
    let response = match status {
        301 | 302 => Response::Redirect,
        200 | 206 | 416 if !tracked => Response::Ignore,
        200 | 206 | 416 if total <= 0 => Response::BadSize,
        200 | 206 | 416 => Response::Read,
        _ => Response::BadStatus,
    };
    Progress { response, total }
}

#[no_mangle]
pub unsafe extern "C" fn tdesktop_web_download_redirect(
    state: &mut State,
    id: i32,
    valid: bool,
) -> Redirect {
    if !valid {
        return Redirect::Invalid;
    }
    let left = state.redirects.get_mut(&id).expect("tracked reply");
    if *left == 0 {
        Redirect::Exhausted
    } else {
        *left -= 1;
        Redirect::Follow
    }
}

#[no_mangle]
pub extern "C" fn tdesktop_web_download_deliver(
    stream: bool,
    ready: i64,
    total: i64,
    buffered: i64,
    memory_limit: i64,
) -> Delivery {
    let too_large = if stream {
        total > MAX_STREAM_SIZE
    } else {
        total > memory_limit || buffered > memory_limit
    };
    if too_large {
        Delivery::TooLarge
    } else if ready < total {
        Delivery::Progress
    } else if stream {
        Delivery::ProgressAndFinished
    } else {
        Delivery::Finished
    }
}
