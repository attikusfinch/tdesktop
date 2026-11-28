// This file is part of Telegram Desktop.
// License: https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL

#[repr(C)]
#[derive(Clone, Copy)]
pub struct Participant {
    id: u64,
    speaking: bool,
    hiding: bool,
}

#[repr(C)]
pub struct Update {
    from: usize,
    to: usize,
    show: bool,
}

#[repr(C)]
pub struct State {
    speaking: bool,
    hide: bool,
    top_most: bool,
}

#[repr(C)]
pub struct UpdateResult {
    count: usize,
    top_most: usize,
    has_blobs: bool,
}

struct Entry {
    participant: Participant,
    hide: bool,
}

// C++ supplies count and incoming_count initialized inputs, and output
// capacity for incoming_count updates and count + incoming_count states.
#[no_mangle]
pub unsafe extern "C" fn tdesktop_group_call_userpics_update(
    current: *const Participant,
    count: usize,
    incoming: *const Participant,
    incoming_count: usize,
    updates: *mut Update,
    states: *mut State,
) -> UpdateResult {
    let mut list = Vec::with_capacity(count + incoming_count);
    for i in 0..count {
        list.push(Entry {
            participant: unsafe { *current.add(i) },
            hide: true,
        });
    }
    for index in 0..incoming_count {
        let user = unsafe { *incoming.add(index) };
        let from = list
            .iter()
            .position(|entry| entry.participant.id == user.id)
            .unwrap_or(list.len());
        let mut to = from;
        let show;
        if from == list.len() {
            show = true;
            // Appends begin unmarked; subsequent updates can rotate past them.
            list.push(Entry {
                participant: user,
                hide: false,
            });
        } else {
            let entry = &mut list[from];
            show = entry.participant.hiding;
            entry.participant = Participant {
                hiding: false,
                ..user
            };
            entry.hide = false;
            if let Some(last) = list.iter().rposition(|entry| !entry.hide) {
                to = last;
                list[from..=to].rotate_left(1);
            }
        }
        unsafe { updates.add(index).write(Update { from, to, show }) };
    }

    let mut top_most = list.len();
    let mut has_blobs = false;
    for (index, entry) in list.iter().enumerate() {
        if top_most == list.len() && !entry.hide {
            top_most = index;
        }
        has_blobs |= entry.participant.speaking;
        unsafe {
            states.add(index).write(State {
                speaking: entry.participant.speaking,
                hide: entry.hide,
                top_most: index == top_most,
            })
        };
    }
    UpdateResult {
        count: list.len(),
        top_most,
        has_blobs,
    }
}

#[no_mangle]
pub extern "C" fn tdesktop_group_call_userpics_max_width(size: i32, shift: i32) -> i32 {
    2 * size + 3 * (size - shift)
}

#[no_mangle]
pub extern "C" fn tdesktop_group_call_userpics_first_left(
    size: i32,
    shift: i32,
    count: i32,
    left: bool,
    center: bool,
) -> i32 {
    let width = size + (count - 1) * (size - shift);
    if left || count == 0 {
        0
    } else if center {
        -width / 2
    } else {
        -width
    }
}

#[repr(C)]
pub struct Position {
    left: i32,
    animate: bool,
}

#[no_mangle]
pub extern "C" fn tdesktop_group_call_userpics_position(
    first: i32,
    step: i32,
    index: i32,
    initialized: bool,
    previous: i32,
) -> Position {
    let left = first + step * index;
    Position {
        left,
        animate: initialized && previous != left,
    }
}

#[repr(C)]
pub struct Visibility {
    from: f64,
    to: f64,
    start: bool,
}

#[no_mangle]
pub extern "C" fn tdesktop_group_call_userpics_visibility(
    hiding: bool,
    animating: bool,
    show: bool,
) -> Visibility {
    let to = if show { 1. } else { 0. };
    Visibility {
        from: 1. - to,
        to,
        start: hiding == show || animating,
    }
}

#[no_mangle]
pub extern "C" fn tdesktop_group_call_userpics_remove(hiding: bool, animating: bool) -> bool {
    hiding && !animating
}

#[no_mangle]
pub extern "C" fn tdesktop_group_call_userpics_refresh(
    empty: bool,
    hiding: bool,
    key_changed: bool,
    masked: bool,
    top_most: bool,
    moving: bool,
) -> bool {
    empty || (!hiding && (key_changed || masked || top_most || !moving))
}

#[repr(C)]
pub struct Speaking {
    hide_since: i64,
    start: bool,
}

#[no_mangle]
pub extern "C" fn tdesktop_group_call_userpics_speaking(
    hide: bool,
    animating: bool,
    last: i64,
    now: i64,
) -> Speaking {
    Speaking {
        hide_since: if !hide {
            0
        } else if last != 0 {
            last
        } else {
            now
        },
        start: !hide && !animating,
    }
}

#[no_mangle]
pub extern "C" fn tdesktop_group_call_userpics_stop_speaking(last: i64, now: i64) -> bool {
    last > 0 && now - last >= 250
}

#[repr(u8)]
pub enum TimerAction {
    Keep,
    Stop,
    Start,
}

#[no_mangle]
pub extern "C" fn tdesktop_group_call_userpics_timer(has_blobs: bool, active: bool) -> TimerAction {
    if !has_blobs {
        TimerAction::Stop
    } else if !active {
        TimerAction::Start
    } else {
        TimerAction::Keep
    }
}

#[no_mangle]
pub extern "C" fn tdesktop_group_call_userpics_random_range(skip: bool, has_blobs: bool) -> i32 {
    if !skip && has_blobs {
        70
    } else {
        0
    }
}

#[no_mangle]
pub extern "C" fn tdesktop_group_call_userpics_random_level(index: i32) -> f64 {
    f64::from(30 + index) / 100.
}

#[no_mangle]
pub extern "C" fn tdesktop_group_call_userpics_scale(
    shown: f64,
    has_blobs: bool,
    level: f64,
    hiding_blobs: bool,
) -> f64 {
    let shown_scale = 0.5 + shown / 2.;
    let level = if hiding_blobs { 1. - level } else { level };
    shown_scale
        * if has_blobs {
            0.8 + (1. - 0.8) * level
        } else {
            1.
        }
}
