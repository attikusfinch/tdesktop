/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/

use std::collections::BTreeMap;
use std::ffi::c_void;
use std::ops::Bound::{Excluded, Unbounded};
use std::ptr;

const IDLE_TIMEOUT: i64 = 15_000;
const MAX_SESSIONS: usize = 8;
const MAX_REMOVALS: i32 = 64;
const SUCCESSES_PER_ATTEMPT: i32 = 3;
const MAX_SUCCESSES: i32 = SUCCESSES_PER_ATTEMPT * MAX_REMOVALS;
const RETRY_ADD_DELAY: i64 = 8_000;
const SLOW_REQUEST: i64 = 8_000;
const TIMEOUTS_BEFORE_REMOVAL: i32 = 4;

#[derive(Clone, Copy)]
struct Queued {
    task: *mut c_void,
    priority: i32,
}

struct Session {
    requested: i32,
    successes: i32,
    limit: i32,
}

impl Session {
    fn new(part: i32) -> Self {
        Self {
            requested: 0,
            successes: 0,
            limit: 4 * part,
        }
    }
}

struct Balance {
    sessions: Vec<Session>,
    total: i32,
    timeouts: i32,
    last_removed: i64,
    removal_index: i32,
    removals: i32,
}

impl Balance {
    fn new(part: i32) -> Self {
        Self {
            sessions: vec![Session::new(part)],
            total: 0,
            timeouts: 0,
            last_removed: 0,
            removal_index: 0,
            removals: 0,
        }
    }

    fn clear_successes(&mut self) {
        for session in &mut self.sessions {
            session.successes = 0;
        }
    }
}

pub struct Scheduler {
    part: i32,
    queues: BTreeMap<i32, Vec<Queued>>,
    balances: BTreeMap<i32, Balance>,
    idle: BTreeMap<i32, IdleEntry>,
}

#[repr(i32)]
pub enum IdleAction {
    None,
    Cancel,
    Schedule,
}

#[repr(C)]
pub struct AmountChange {
    amount: i32,
    idle: IdleAction,
}

#[repr(C)]
#[derive(Clone, Copy)]
pub struct IdleEntry {
    when: i64,
    dc: i32,
    retry: bool,
}

// The native manager owns the handle and calls it on the main thread.
// Task pointers are opaque identities. Native code removes them before disposal.
#[no_mangle]
pub extern "C" fn tg_download_sessions_new(part: i32) -> *mut Scheduler {
    Box::into_raw(Box::new(Scheduler {
        part,
        queues: BTreeMap::new(),
        balances: BTreeMap::new(),
        idle: BTreeMap::new(),
    }))
}

#[no_mangle]
pub unsafe extern "C" fn tg_download_sessions_drop(state: *mut Scheduler) {
    drop(Box::from_raw(state));
}

#[no_mangle]
pub unsafe extern "C" fn tg_download_sessions_enqueue(
    state: *mut Scheduler,
    dc: i32,
    task: *mut c_void,
    priority: i32,
) {
    let queue = (*state).queues.entry(dc).or_default();
    // Find the insertion point in the old order, including the task itself.
    let target = queue
        .iter()
        .position(|entry| entry.priority <= priority)
        .unwrap_or(queue.len());
    let current = match queue.iter().position(|entry| entry.task == task) {
        Some(index) => {
            queue[index].priority = priority;
            index
        }
        None => {
            queue.push(Queued { task, priority });
            queue.len() - 1
        }
    };
    if target < current {
        queue[target..=current].rotate_right(1);
    } else if target > current + 1 {
        queue[current..target].rotate_left(1);
    }
}

#[no_mangle]
pub unsafe extern "C" fn tg_download_sessions_remove(
    state: *mut Scheduler,
    dc: i32,
    task: *mut c_void,
) {
    (*state)
        .queues
        .entry(dc)
        .or_default()
        .retain(|entry| entry.task != task);
}

#[no_mangle]
pub unsafe extern "C" fn tg_download_sessions_reset_generation(state: *mut Scheduler) {
    for queue in (*state).queues.values_mut() {
        if let Some(first) = queue.iter().position(|entry| entry.priority == 0) {
            for entry in &mut queue[first..] {
                if entry.priority != 0 {
                    assert_eq!(entry.priority, -1);
                    break;
                }
                entry.priority = -1;
            }
        }
    }
}

#[no_mangle]
pub unsafe extern "C" fn tg_download_sessions_next(
    state: *mut Scheduler,
    dc: i32,
    ready: unsafe extern "C" fn(*const c_void) -> bool,
    index: *mut i32,
) -> *mut c_void {
    let (best, count) = {
        let scheduler = &mut *state;
        let part = scheduler.part;
        let balance = scheduler
            .balances
            .entry(dc)
            .or_insert_with(|| Balance::new(part));
        let (best, session) = balance
            .sessions
            .iter()
            .enumerate()
            .min_by_key(|(_, session)| {
                if session.requested < session.limit {
                    session.requested
                } else {
                    16 * part
                }
            })
            .unwrap();
        if session.requested + part > session.limit {
            return ptr::null_mut();
        }
        let queue = scheduler.queues.entry(dc).or_default();
        let count = match queue.first() {
            Some(first) if balance.total > 0 && first.priority > 0 => {
                queue.partition_point(|entry| entry.priority == first.priority)
            }
            _ => queue.len(),
        };
        (best, count)
    };
    for position in 0..count {
        let task = tg_download_sessions_task_at(state, dc, position);
        // No Rust reference to the scheduler crosses a native callback.
        if !task.is_null() && ready(task) {
            *index = best as i32;
            return task;
        }
    }
    ptr::null_mut()
}

#[no_mangle]
pub unsafe extern "C" fn tg_download_sessions_change(
    state: *mut Scheduler,
    dc: i32,
    index: i32,
    delta: i32,
) -> AmountChange {
    let balance = (*state).balances.get_mut(&dc).unwrap();
    let session = &mut balance.sessions[index as usize];
    session.requested += delta;
    let amount = session.requested;
    balance.total += delta;
    let idle = if delta > 0 {
        IdleAction::Cancel
    } else if balance
        .sessions
        .iter()
        .all(|session| session.requested <= 0)
    {
        IdleAction::Schedule
    } else {
        IdleAction::None
    };
    AmountChange { amount, idle }
}

#[no_mangle]
pub unsafe extern "C" fn tg_download_sessions_overloaded(
    state: *const Scheduler,
    dc: i32,
    index: i32,
    amount: i32,
    sent: i64,
) -> bool {
    let balance = (*state).balances.get(&dc).unwrap();
    sent <= balance.last_removed || amount > balance.sessions[index as usize].limit
}

#[no_mangle]
pub unsafe extern "C" fn tg_download_sessions_success_limit(
    state: *mut Scheduler,
    dc: i32,
    index: i32,
    amount: i32,
    duration: i64,
) -> i32 {
    if duration >= SLOW_REQUEST {
        return -1;
    }
    let part = (*state).part;
    let session = &mut (*state).balances.get_mut(&dc).unwrap().sessions[index as usize];
    if amount == session.limit && session.limit < 16 * part {
        session.limit = (session.limit + part).min(16 * part);
        session.limit
    } else {
        0
    }
}

#[no_mangle]
pub unsafe extern "C" fn tg_download_sessions_record_success(
    state: *mut Scheduler,
    dc: i32,
    index: i32,
) -> bool {
    let balance = (*state).balances.get_mut(&dc).unwrap();
    let session = &mut balance.sessions[index as usize];
    session.successes = (session.successes + 1).min(MAX_SUCCESSES);
    let required = (balance.removals + 1) * SUCCESSES_PER_ATTEMPT;
    if balance
        .sessions
        .iter()
        .any(|session| session.successes < required)
    {
        return false;
    }
    balance.clear_successes();
    if balance.timeouts > 0 {
        balance.timeouts -= 1;
        return false;
    }
    balance.sessions.len() < MAX_SESSIONS
}

#[no_mangle]
pub unsafe extern "C" fn tg_download_sessions_try_add(
    state: *mut Scheduler,
    dc: i32,
    now: i64,
) -> i32 {
    let part = (*state).part;
    let balance = (*state).balances.get_mut(&dc).unwrap();
    let delay = i64::from(balance.removals + 1) * RETRY_ADD_DELAY;
    if balance.last_removed != 0 && now < balance.last_removed + delay {
        return 0;
    }
    balance.sessions.push(Session::new(part));
    balance.sessions.len() as i32
}

#[no_mangle]
pub unsafe extern "C" fn tg_download_sessions_choose(state: *const Scheduler, dc: i32) -> i32 {
    (*state)
        .balances
        .get(&dc)
        .unwrap()
        .sessions
        .iter()
        .enumerate()
        .min_by_key(|(_, session)| session.requested)
        .unwrap()
        .0 as i32
}

#[no_mangle]
pub unsafe extern "C" fn tg_download_sessions_has_session(
    state: *const Scheduler,
    dc: i32,
    index: i32,
) -> bool {
    (*state)
        .balances
        .get(&dc)
        .is_some_and(|balance| (index as usize) < balance.sessions.len())
}

#[no_mangle]
pub unsafe extern "C" fn tg_download_sessions_timeout(state: *mut Scheduler, dc: i32) -> i32 {
    let balance = (*state).balances.get_mut(&dc).unwrap();
    balance.clear_successes();
    if balance.sessions.len() == 1 {
        return -1;
    }
    balance.timeouts += 1;
    if balance.timeouts < TIMEOUTS_BEFORE_REMOVAL {
        return -1;
    }
    balance.timeouts = 0;
    (balance.sessions.len() - 1) as i32
}

#[no_mangle]
pub unsafe extern "C" fn tg_download_sessions_begin_remove(
    state: *mut Scheduler,
    dc: i32,
    index: i32,
) {
    let scheduler = &mut *state;
    scheduler.queues.entry(dc).or_default();
    let balance = scheduler.balances.get_mut(&dc).unwrap();
    if balance.removal_index == index {
        balance.removals = (balance.removals + 1).min(MAX_REMOVALS);
    } else {
        balance.removal_index = index;
        balance.removals = 1;
    }
    // Block new sends while native cancellations decrement the old load
    // and synchronously choose a replacement session for each request.
    balance.sessions[index as usize].requested += 16 * scheduler.part * MAX_SESSIONS as i32;
}

#[no_mangle]
pub unsafe extern "C" fn tg_download_sessions_task_at(
    state: *const Scheduler,
    dc: i32,
    position: usize,
) -> *mut c_void {
    (*state)
        .queues
        .get(&dc)
        .and_then(|queue| queue.get(position))
        .map_or(ptr::null_mut(), |entry| entry.task)
}

#[no_mangle]
pub unsafe extern "C" fn tg_download_sessions_finish_remove(
    state: *mut Scheduler,
    dc: i32,
    index: i32,
) {
    let part = (*state).part;
    let sessions = &mut (*state).balances.get_mut(&dc).unwrap().sessions;
    assert_eq!(index as usize + 1, sessions.len());
    assert_eq!(
        sessions.last().unwrap().requested,
        16 * part * MAX_SESSIONS as i32
    );
    sessions.pop();
}

#[no_mangle]
pub unsafe extern "C" fn tg_download_sessions_is_idle(state: *const Scheduler, dc: i32) -> bool {
    (*state).balances.get(&dc).unwrap().total == 0
}

#[no_mangle]
pub unsafe extern "C" fn tg_download_sessions_mark_removed(
    state: *mut Scheduler,
    dc: i32,
    now: i64,
) {
    (*state).balances.get_mut(&dc).unwrap().last_removed = now;
}

#[no_mangle]
pub unsafe extern "C" fn tg_download_sessions_has_idle_deadline(
    state: *const Scheduler,
    dc: i32,
) -> bool {
    (*state).idle.contains_key(&dc)
}

#[no_mangle]
pub unsafe extern "C" fn tg_download_sessions_has_idle_deadlines(state: *const Scheduler) -> bool {
    !(*state).idle.is_empty()
}

#[no_mangle]
pub unsafe extern "C" fn tg_download_sessions_schedule_idle(
    state: *mut Scheduler,
    dc: i32,
    now: i64,
    retry: bool,
) {
    (*state).idle.entry(dc).or_insert(IdleEntry {
        when: now + IDLE_TIMEOUT,
        dc,
        retry,
    });
}

#[no_mangle]
pub unsafe extern "C" fn tg_download_sessions_cancel_idle(state: *mut Scheduler, dc: i32) -> bool {
    (*state).idle.remove(&dc);
    (*state).idle.is_empty()
}

#[no_mangle]
pub unsafe extern "C" fn tg_download_sessions_next_idle(
    state: *const Scheduler,
    after: i64,
    entry: *mut IdleEntry,
) -> bool {
    let lower = i32::try_from(after).map_or(Unbounded, Excluded);
    if let Some((_, next)) = (*state).idle.range((lower, Unbounded)).next() {
        *entry = *next;
        true
    } else {
        false
    }
}

#[no_mangle]
pub unsafe extern "C" fn tg_download_sessions_prepare_idle(
    state: *mut Scheduler,
    dc: i32,
    retry: bool,
) -> i32 {
    let part = (*state).part;
    let Some(balance) = (*state).balances.get_mut(&dc) else {
        return 0;
    };
    assert_eq!(balance.total, 0);
    if !retry {
        let mut sessions = std::mem::take(&mut balance.sessions);
        *balance = Balance::new(part);
        for session in &mut sessions {
            assert_eq!(session.requested, 0);
            *session = Session::new(part);
        }
        balance.sessions = sessions;
    }
    MAX_SESSIONS as i32
}

#[no_mangle]
pub unsafe extern "C" fn tg_download_sessions_finish_idle(
    state: *mut Scheduler,
    dc: i32,
    now: i64,
    retired: bool,
    when: *mut i64,
) -> bool {
    let idle = &mut (*state).idle;
    if retired {
        idle.remove(&dc);
        return false;
    }
    if let Some(entry) = idle.get_mut(&dc) {
        entry.when = now + IDLE_TIMEOUT;
        entry.retry = true;
        *when = entry.when;
        true
    } else {
        false
    }
}
