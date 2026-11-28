use std::collections::BTreeMap;
use std::ffi::c_void;

const RECENT: usize = 0;
const FIRST_GROUP: usize = 6;
const MAX_TIMEOUT_MS: i64 = 6 * 60 * 60 * 1000;

#[derive(Default)]
struct Request {
    id: i32,
    hash: u64,
}

#[derive(Default)]
pub struct EmojiStatuses {
    requests: [Request; 10],
    recent_scheduled: bool,
    clearing: BTreeMap<usize, i32>,
}

type Clock = unsafe extern "C" fn(*mut c_void) -> i32;
type Clear = unsafe extern "C" fn(*mut c_void, usize);
type Timer = unsafe extern "C" fn(*mut c_void, i64);
type ReadEntry = unsafe extern "C" fn(*mut c_void, usize) -> bool;
type VisitEntry = unsafe extern "C" fn(*mut c_void);

#[no_mangle]
pub extern "C" fn tdesktop_emoji_statuses_create() -> *mut EmojiStatuses {
    Box::into_raw(Box::new(EmojiStatuses::default()))
}

#[no_mangle]
pub unsafe extern "C" fn tdesktop_emoji_statuses_destroy(state: *mut EmojiStatuses) {
    drop(unsafe { Box::from_raw(state) });
}

#[no_mangle]
pub unsafe extern "C" fn tdesktop_emoji_statuses_prepare(
    state: *mut EmojiStatuses,
    slot: u8,
    hash: *mut u64,
) -> bool {
    let state = unsafe { &mut *state };
    let slot = usize::from(slot);
    let request = &state.requests[slot];
    if request.id != 0 {
        return false;
    }
    if slot == RECENT {
        state.recent_scheduled = false;
    }
    unsafe { *hash = request.hash };
    true
}

#[no_mangle]
pub unsafe extern "C" fn tdesktop_emoji_statuses_sent(
    state: *mut EmojiStatuses,
    slot: u8,
    id: i32,
) {
    unsafe { &mut *state }.requests[usize::from(slot)].id = id;
}

#[no_mangle]
pub unsafe extern "C" fn tdesktop_emoji_statuses_finished(
    state: *mut EmojiStatuses,
    slot: u8,
    failed: bool,
) {
    let slot = usize::from(slot);
    let request = &mut unsafe { &mut *state }.requests[slot];
    request.id = 0;
    if failed && slot < FIRST_GROUP {
        request.hash = 0;
    }
}

#[no_mangle]
pub unsafe extern "C" fn tdesktop_emoji_statuses_set_hash(
    state: *mut EmojiStatuses,
    slot: u8,
    hash: u64,
) {
    unsafe { &mut *state }.requests[usize::from(slot)].hash = hash;
}

#[no_mangle]
pub unsafe extern "C" fn tdesktop_emoji_statuses_schedule_recent(
    state: *mut EmojiStatuses,
) -> bool {
    let state = unsafe { &mut *state };
    if state.requests[RECENT].id != 0 || state.recent_scheduled {
        return false;
    }
    state.recent_scheduled = true;
    true
}

#[no_mangle]
pub unsafe extern "C" fn tdesktop_emoji_statuses_recent_scheduled(
    state: *const EmojiStatuses,
) -> bool {
    unsafe { &*state }.recent_scheduled
}

// The native caller owns the Qt values and the synchronous callback context.
#[no_mangle]
pub unsafe extern "C" fn tdesktop_emoji_statuses_read_list(
    count: usize,
    context: *mut c_void,
    read: ReadEntry,
    append: VisitEntry,
    empty: Option<VisitEntry>,
) {
    for index in 0..count {
        if unsafe { read(context, index) } {
            unsafe { append(context) };
        } else if let Some(empty) = empty {
            unsafe { empty(context) };
        }
    }
}

#[no_mangle]
pub unsafe extern "C" fn tdesktop_emoji_statuses_clear_at(
    state: *const EmojiStatuses,
    peer: usize,
) -> i32 {
    unsafe { &*state }.clearing.get(&peer).copied().unwrap_or(0)
}

fn register(state: &mut EmojiStatuses, peer: usize, until: i32) -> ClearAction {
    if until == 0 {
        state.clearing.remove(&peer);
        return if state.clearing.is_empty() {
            ClearAction::Cancel
        } else {
            ClearAction::Keep
        };
    }
    if state.clearing.insert(peer, until) == Some(until) {
        return ClearAction::Keep;
    }
    // The native flat_map breaks ties by peer pointer order.
    match state.clearing.iter().min_by_key(|(_, deadline)| **deadline) {
        Some((&first, _)) if first == peer => ClearAction::CheckClock,
        _ => ClearAction::Keep,
    }
}

enum ClearAction {
    Keep,
    Cancel,
    CheckClock,
}

fn timeout_ms(wait: i32) -> i64 {
    (i64::from(wait) * 1000).min(MAX_TIMEOUT_MS)
}

#[no_mangle]
pub unsafe extern "C" fn tdesktop_emoji_statuses_register_clear(
    state: *mut EmojiStatuses,
    peer: usize,
    until: i32,
    context: *mut c_void,
    clock: Clock,
    clear: Clear,
    timer: Timer,
) {
    let action = register(unsafe { &mut *state }, peer, until);
    match action {
        ClearAction::Keep => {}
        ClearAction::Cancel => unsafe { timer(context, 0) },
        ClearAction::CheckClock => {
            let now = unsafe { clock(context) };
            if now < until {
                unsafe { timer(context, timeout_ms(until.wrapping_sub(now))) };
            } else {
                // The overdue registration and the sweep read the clock separately.
                unsafe {
                    tdesktop_emoji_statuses_process_clear(state, context, clock, clear, timer)
                };
            }
        }
    }
}

#[no_mangle]
pub unsafe extern "C" fn tdesktop_emoji_statuses_process_clear(
    state: *mut EmojiStatuses,
    context: *mut c_void,
    clock: Clock,
    clear: Clear,
    timer: Timer,
) {
    let now = unsafe { clock(context) };
    let snapshot = std::mem::take(&mut unsafe { &mut *state }.clearing);
    let mut remaining = BTreeMap::new();
    let mut min_wait = 0;
    for (peer, until) in snapshot {
        if now < until {
            let wait = until.wrapping_sub(now);
            if min_wait == 0 || min_wait > wait {
                min_wait = wait;
            }
            remaining.insert(peer, until);
        } else {
            // setEmojiStatus can synchronously register more peers.
            unsafe { clear(context, peer) };
        }
    }
    let live = &mut unsafe { &mut *state }.clearing;
    if live.is_empty() {
        *live = remaining;
    } else {
        for (peer, until) in remaining {
            live.entry(peer).or_insert(until);
        }
    }
    // The original final timer decision uses the snapshot, even after reentry.
    unsafe { timer(context, timeout_ms(min_wait)) };
}

#[cfg(test)]
mod tests {
    use super::*;

    #[derive(Debug, PartialEq)]
    enum Event {
        Clock(i32),
        Clear(usize),
        Timer(i64),
    }

    struct Model {
        state: EmojiStatuses,
        clock: std::collections::VecDeque<i32>,
        events: Vec<Event>,
        reenter: bool,
    }

    impl Model {
        fn new(clock: impl IntoIterator<Item = i32>) -> Self {
            Self {
                state: EmojiStatuses::default(),
                clock: clock.into_iter().collect(),
                events: Vec::new(),
                reenter: false,
            }
        }

        fn register(&mut self, peer: usize, until: i32) {
            let context = self as *mut Self;
            unsafe {
                tdesktop_emoji_statuses_register_clear(
                    std::ptr::addr_of_mut!((*context).state),
                    peer,
                    until,
                    context.cast(),
                    read_clock,
                    clear_peer,
                    set_timer,
                );
            }
        }

        fn sweep(&mut self) {
            let context = self as *mut Self;
            unsafe {
                tdesktop_emoji_statuses_process_clear(
                    std::ptr::addr_of_mut!((*context).state),
                    context.cast(),
                    read_clock,
                    clear_peer,
                    set_timer,
                );
            }
        }
    }

    unsafe extern "C" fn read_clock(context: *mut c_void) -> i32 {
        let model = context.cast::<Model>();
        let now = unsafe { (*model).clock.pop_front().unwrap() };
        unsafe { (*model).events.push(Event::Clock(now)) };
        now
    }

    unsafe extern "C" fn clear_peer(context: *mut c_void, peer: usize) {
        let model = context.cast::<Model>();
        unsafe {
            (*model).events.push(Event::Clear(peer));
            if (*model).reenter && peer == 1 {
                tdesktop_emoji_statuses_register_clear(
                    std::ptr::addr_of_mut!((*model).state),
                    2,
                    130,
                    context,
                    read_clock,
                    clear_peer,
                    set_timer,
                );
            }
        }
    }

    unsafe extern "C" fn set_timer(context: *mut c_void, timeout: i64) {
        unsafe {
            (*context.cast::<Model>())
                .events
                .push(Event::Timer(timeout))
        };
    }

    #[test]
    fn tied_deadlines_cap_and_removal_follow_native_timer_order() {
        let mut model = Model::new([100, 100, 30_000]);
        model.register(2, 30_000);
        model.register(3, 30_000);
        model.register(1, 30_000);
        model.register(1, 30_000);
        model.register(1, 0);
        model.sweep();
        assert_eq!(
            model.events,
            [
                Event::Clock(100),
                Event::Timer(MAX_TIMEOUT_MS),
                Event::Clock(100),
                Event::Timer(MAX_TIMEOUT_MS),
                Event::Clock(30_000),
                Event::Clear(2),
                Event::Clear(3),
                Event::Timer(0),
            ],
        );
        assert!(model.state.clearing.is_empty());
    }

    #[test]
    fn overdue_registration_reads_clock_twice() {
        let mut model = Model::new([110, 90]);
        model.register(1, 100);
        assert_eq!(
            model.events,
            [Event::Clock(110), Event::Clock(90), Event::Timer(10_000)],
        );
    }

    #[test]
    fn sweep_keeps_reentrant_deadline_and_arms_from_snapshot() {
        let mut model = Model::new([90, 90, 100, 100]);
        model.register(2, 150);
        model.register(1, 100);
        model.events.clear();
        model.reenter = true;
        model.sweep();
        assert_eq!(
            model.events,
            [
                Event::Clock(100),
                Event::Clear(1),
                Event::Clock(100),
                Event::Timer(30_000),
                Event::Timer(50_000),
            ],
        );
        assert_eq!(model.state.clearing, BTreeMap::from([(2, 130)]));
    }

    #[test]
    fn list_visits_in_order_and_reports_empty_inline() {
        #[derive(Default)]
        struct List {
            index: usize,
            events: Vec<(usize, &'static str)>,
        }

        unsafe extern "C" fn read(context: *mut c_void, index: usize) -> bool {
            let list = unsafe { &mut *context.cast::<List>() };
            list.index = index;
            list.events.push((index, "read"));
            index != 1
        }

        unsafe extern "C" fn append(context: *mut c_void) {
            let list = unsafe { &mut *context.cast::<List>() };
            list.events.push((list.index, "append"));
        }

        unsafe extern "C" fn empty(context: *mut c_void) {
            let list = unsafe { &mut *context.cast::<List>() };
            list.events.push((list.index, "empty"));
        }

        let mut list = List::default();
        unsafe {
            tdesktop_emoji_statuses_read_list(
                3,
                (&mut list as *mut List).cast(),
                read,
                append,
                Some(empty),
            );
        }
        assert_eq!(
            list.events,
            [
                (0, "read"),
                (0, "append"),
                (1, "read"),
                (1, "empty"),
                (2, "read"),
                (2, "append"),
            ],
        );
    }

    #[test]
    fn request_completion_preserves_group_hash_on_failure_and_reopens_slot() {
        let mut state = EmojiStatuses::default();
        let mut hash = 0;
        unsafe {
            assert!(tdesktop_emoji_statuses_schedule_recent(&mut state));
            assert!(!tdesktop_emoji_statuses_schedule_recent(&mut state));
            assert!(tdesktop_emoji_statuses_prepare(&mut state, 0, &mut hash));
            assert!(!tdesktop_emoji_statuses_recent_scheduled(&state));
            tdesktop_emoji_statuses_sent(&mut state, 0, 17);
            assert!(!tdesktop_emoji_statuses_prepare(&mut state, 0, &mut hash));
            assert!(!tdesktop_emoji_statuses_schedule_recent(&mut state));
            for (slot, expected) in [(0, 0), (6, u64::from(u32::MAX))] {
                tdesktop_emoji_statuses_set_hash(&mut state, slot, u64::from(u32::MAX));
                tdesktop_emoji_statuses_finished(&mut state, slot, false);
                assert!(tdesktop_emoji_statuses_prepare(&mut state, slot, &mut hash));
                assert_eq!(hash, u64::from(u32::MAX));
                tdesktop_emoji_statuses_sent(&mut state, slot, 18);
                tdesktop_emoji_statuses_finished(&mut state, slot, true);
                assert!(tdesktop_emoji_statuses_prepare(&mut state, slot, &mut hash));
                assert_eq!(hash, expected);
            }
        }
    }
}
