// PTS sequencing ported from data/data_pts_waiter.{h,cpp}.
// License and copyright: https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL

use std::collections::BTreeMap;
use std::ffi::c_void;

const WAIT_FOR_SKIPPED_TIMEOUT: i64 = 1000;

const TIMER: u8 = 0;
const STORE: u8 = 1;
const APPLY_INPUT: u8 = 2;
const APPLY_QUEUED: u8 = 3;
const CLEAR: u8 = 4;

const QUERY_CURRENT: u8 = 0;
const QUERY_REQUESTING: u8 = 1;
const QUERY_WAITING_SKIPPED: u8 = 2;
const QUERY_WAITING_SHORT: u8 = 3;

const CMD_INIT: u8 = 0;
const CMD_REQUESTING: u8 = 1;
const CMD_WAIT_SKIPPED: u8 = 2;
const CMD_WAIT_SHORT: u8 = 3;
const CMD_CLEAR: u8 = 4;
const CMD_REPLAY: u8 = 5;
const CMD_UPDATED: u8 = 6;
const CMD_UPDATE_AND_APPLY: u8 = 7;

const PLAIN: u8 = 0;

#[derive(Clone, Default)]
pub struct PtsWaiter {
    good: i32,
    last: i32,
    count: i64,
    apply_level: i32,
    requesting: bool,
    waiting_skipped: bool,
    waiting_short: bool,
    counter: u32,
    generation: u64,
    index: BTreeMap<u64, u8>,
}

type Effect = unsafe extern "C" fn(*mut c_void, u8, u8, u64, i64);

// Effects are synchronous and may reenter with the same state pointer.
// Never hold a reference into the state while invoking an effect.
struct Operation {
    state: *mut PtsWaiter,
    context: *mut c_void,
    effect: Effect,
}

impl Operation {
    fn emit(&self, action: u8, kind: u8, key: u64, delay: i64) {
        unsafe { (self.effect)(self.context, action, kind, key, delay) };
    }

    fn clear(&self) {
        unsafe {
            let state = &mut *self.state;
            state.index.clear();
            state.generation = state.generation.wrapping_add(1);
        }
        self.emit(CLEAR, PLAIN, 0, 0);
        unsafe { (*self.state).apply_level = 0 };
    }

    fn init(&self, pts: i32) {
        unsafe {
            let state = &mut *self.state;
            state.good = pts;
            state.last = pts;
            state.count = i64::from(pts);
        }
        self.clear();
    }

    fn wait(&self, short: bool, delay: i64) {
        if delay >= 0 {
            self.emit(TIMER, PLAIN, 0, delay);
        }
        let cancel = unsafe {
            let state = &mut *self.state;
            if short {
                state.waiting_short = delay >= 0;
            } else {
                state.waiting_skipped = delay >= 0;
            }
            !state.waiting_short && !state.waiting_skipped
        };
        if cancel {
            self.emit(TIMER, PLAIN, 0, -1);
        }
    }

    fn enqueue(&self, pts: i32, kind: u8) {
        let key = unsafe {
            let state = &mut *self.state;
            state.counter = state.counter.wrapping_add(1);
            let key = (u64::from(pts as u32) << 32) | u64::from(state.counter);
            state.index.entry(key).or_insert(kind);
            key
        };
        self.emit(STORE, kind, key, 0);
    }

    fn replay(&self) {
        if !unsafe { (*self.state).waiting_skipped } {
            return;
        }
        self.wait(false, -1);
        let (generation, entries) = unsafe {
            let state = &mut *self.state;
            if state.index.is_empty() {
                return;
            }
            state.apply_level = state.apply_level.checked_add(1).unwrap();
            let entries = state
                .index
                .iter()
                .map(|(&key, &kind)| (key, kind))
                .collect::<Vec<_>>();
            (state.generation, entries)
        };
        for (key, kind) in entries {
            self.emit(APPLY_QUEUED, kind, key, 0);
            // A callback can reset or move the queue. Subsequent keys then
            // belong to an obsolete replay and may have no native payload.
            if unsafe { (*self.state).generation != generation } {
                return;
            }
        }
        unsafe {
            let state = &mut *self.state;
            state.apply_level = state.apply_level.checked_sub(1).unwrap();
        }
        self.clear();
    }

    fn updated(&self, pts: i32, count: i32, kind: u8) -> bool {
        let state = unsafe { &mut *self.state };
        if state.requesting || state.apply_level != 0 {
            return true;
        }
        if pts <= state.good && count > 0 {
            return false;
        }
        if state.good <= 0 {
            self.init(pts);
            return true;
        }

        state.last = state.last.max(pts);
        state.count += i64::from(count);
        if i64::from(state.last) == state.count {
            state.good = state.last;
            return true;
        }
        let delay = if i64::from(state.last) < state.count {
            1
        } else {
            WAIT_FOR_SKIPPED_TIMEOUT
        };
        self.wait(false, delay);
        if count == 0 {
            return true;
        }
        if kind != PLAIN {
            self.enqueue(pts, kind);
        }
        false
    }

    fn update_and_apply(&self, pts: i32, count: i32, kind: u8) -> bool {
        if !self.updated(pts, count, kind) {
            return false;
        }
        if kind == PLAIN {
            self.replay();
        } else if unsafe { (*self.state).waiting_skipped && !(*self.state).index.is_empty() } {
            self.enqueue(pts, kind);
            self.replay();
        } else {
            self.emit(APPLY_INPUT, kind, 0, 0);
        }
        true
    }
}

#[unsafe(no_mangle)]
pub extern "C" fn tg_rust_pts_waiter_new() -> *mut PtsWaiter {
    Box::into_raw(Box::default())
}

#[unsafe(no_mangle)]
pub unsafe extern "C" fn tg_rust_pts_waiter_copy(state: *const PtsWaiter) -> *mut PtsWaiter {
    Box::into_raw(Box::new(unsafe { (*state).clone() }))
}

#[unsafe(no_mangle)]
pub unsafe extern "C" fn tg_rust_pts_waiter_take(state: *mut PtsWaiter) -> *mut PtsWaiter {
    let state = unsafe { &mut *state };
    let moved = Box::new(PtsWaiter {
        index: std::mem::take(&mut state.index),
        apply_level: 0,
        ..*state
    });
    state.generation = state.generation.wrapping_add(1);
    state.apply_level = 0;
    Box::into_raw(moved)
}

#[unsafe(no_mangle)]
pub unsafe extern "C" fn tg_rust_pts_waiter_free(state: *mut PtsWaiter) {
    drop(unsafe { Box::from_raw(state) });
}

#[unsafe(no_mangle)]
pub unsafe extern "C" fn tg_rust_pts_waiter_query(state: *const PtsWaiter, field: u8) -> i32 {
    let state = unsafe { &*state };
    match field {
        QUERY_CURRENT => state.good,
        QUERY_REQUESTING => state.requesting as i32,
        QUERY_WAITING_SKIPPED => state.waiting_skipped as i32,
        QUERY_WAITING_SHORT => state.waiting_short as i32,
        _ => unreachable!(),
    }
}

#[unsafe(no_mangle)]
pub unsafe extern "C" fn tg_rust_pts_waiter_run(
    state: *mut PtsWaiter,
    context: *mut c_void,
    effect: Effect,
    command: u8,
    kind: u8,
    pts: i32,
    count: i32,
    delay: i64,
) -> u8 {
    let operation = Operation {
        state,
        context,
        effect,
    };
    match command {
        CMD_INIT => operation.init(pts),
        CMD_REQUESTING => {
            unsafe { (*state).requesting = pts != 0 };
            if pts != 0 {
                operation.clear();
            }
        }
        CMD_WAIT_SKIPPED => operation.wait(false, delay),
        CMD_WAIT_SHORT => operation.wait(true, delay),
        CMD_CLEAR => operation.clear(),
        CMD_REPLAY => operation.replay(),
        CMD_UPDATED => return u8::from(operation.updated(pts, count, kind)),
        CMD_UPDATE_AND_APPLY => return u8::from(operation.update_and_apply(pts, count, kind)),
        _ => unreachable!(),
    }
    0
}
