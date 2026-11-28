use std::collections::BTreeMap;

const TYPING: i32 = 0;
const SPEAKING: i32 = 13;
const TYPING_INTERVAL: i64 = 5_000;
const SPEAKING_INTERVAL: i64 = 3_000;
const STOP_TYPING_TIMEOUT: i64 = 5_000;

// History is an opaque identity. Sorting by key preserves the original lookup
// order when removing a completed request by its ID.
type Key = (usize, i64, i32);

#[derive(Default)]
pub struct State {
    requests: BTreeMap<Key, i32>,
    updated: BTreeMap<Key, i64>,
}

#[repr(C)]
pub struct Cancellation {
    request_id: i32,
    pending: bool,
}

impl From<Option<i32>> for Cancellation {
    fn from(request: Option<i32>) -> Self {
        Self {
            request_id: request.unwrap_or_default(),
            pending: request.is_some(),
        }
    }
}

#[repr(C)]
pub struct Update {
    cancellation: Cancellation,
    send: bool,
}

impl State {
    fn update(&mut self, key: Key, now: i64, doing: bool) -> Update {
        let accepted = if doing {
            let interval = if key.2 == SPEAKING {
                SPEAKING_INTERVAL
            } else {
                TYPING_INTERVAL
            };
            if self
                .updated
                .get(&key)
                .is_some_and(|&until| until > now + interval)
            {
                false
            } else {
                self.updated.insert(key, now + 2 * interval);
                true
            }
        } else if self.updated.get(&key).is_some_and(|&until| until > now) {
            self.updated.remove(&key);
            true
        } else {
            false
        };

        Update {
            cancellation: if accepted {
                self.requests.get(&key).copied()
            } else {
                None
            }
            .into(),
            send: accepted && doing,
        }
    }
}

#[no_mangle]
pub extern "C" fn tdesktop_send_progress_create() -> *mut State {
    Box::into_raw(Box::new(State::default()))
}

#[no_mangle]
pub unsafe extern "C" fn tdesktop_send_progress_destroy(state: *mut State) {
    drop(unsafe { Box::from_raw(state) });
}

#[no_mangle]
pub extern "C" fn tdesktop_send_progress_update(
    state: &mut State,
    history: usize,
    topic: i64,
    kind: i32,
    now: i64,
    doing: bool,
) -> Update {
    state.update((history, topic, kind), now, doing)
}

#[no_mangle]
pub extern "C" fn tdesktop_send_progress_cancel(
    state: &mut State,
    history: usize,
    topic: i64,
    kind: i32,
) -> Cancellation {
    state.requests.get(&(history, topic, kind)).copied().into()
}

#[no_mangle]
pub extern "C" fn tdesktop_send_progress_cancelled(
    state: &mut State,
    history: usize,
    topic: i64,
    kind: i32,
    request_id: i32,
) {
    let key = (history, topic, kind);
    if state.requests.get(&key) == Some(&request_id) {
        state.requests.remove(&key);
    }
}

#[no_mangle]
pub extern "C" fn tdesktop_send_progress_sent(
    state: &mut State,
    history: usize,
    topic: i64,
    kind: i32,
    request_id: i32,
) -> i64 {
    state
        .requests
        .entry((history, topic, kind))
        .or_insert(request_id);
    if kind == TYPING {
        STOP_TYPING_TIMEOUT
    } else {
        0
    }
}

#[no_mangle]
pub extern "C" fn tdesktop_send_progress_done(state: &mut State, request_id: i32) {
    let key = state
        .requests
        .iter()
        .find_map(|(&key, &pending)| (pending == request_id).then_some(key));
    if let Some(key) = key {
        state.requests.remove(&key);
    }
}
