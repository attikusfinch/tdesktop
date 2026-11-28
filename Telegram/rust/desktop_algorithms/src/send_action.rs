use std::collections::BTreeMap;
use std::ffi::c_void;

const TYPING: i32 = 0;
const PLAY_GAME: i32 = 12;
const SPEAKING: i32 = 13;
const ACTIVITY_DURATION: i64 = 6_000;
const GAME_DURATION: i64 = 10_000;

struct Action {
    kind: i32,
    until: i64,
    _progress: i32,
}

#[derive(Default)]
pub struct State {
    // C++ supplies the user pointer's address, the key used by the original flat maps.
    typing: BTreeMap<usize, i64>,
    speaking: BTreeMap<usize, i64>,
    actions: BTreeMap<usize, Action>,
}

#[repr(i32)]
enum GroupSize {
    None,
    One,
    Two,
    Many,
}

#[repr(C)]
struct Group {
    size: GroupSize,
    count: i32,
    first: usize,
    last: usize,
}

impl Group {
    fn from_users<T>(users: &BTreeMap<usize, T>) -> Self {
        let count = users.len();
        let mut group = Self {
            size: match count {
                0 => GroupSize::None,
                1 => GroupSize::One,
                2 => GroupSize::Two,
                _ => GroupSize::Many,
            },
            count: count as i32,
            first: 0,
            last: 0,
        };
        if matches!(group.size, GroupSize::One | GroupSize::Two) {
            group.first = *users.first_key_value().unwrap().0;
        }
        if matches!(group.size, GroupSize::Two) {
            group.last = *users.last_key_value().unwrap().0;
        }
        group
    }
}

#[repr(i32)]
enum Status {
    Keep,
    Finish,
    Typing,
    Action,
    Game,
}

#[repr(i32)]
enum Speaking {
    Keep,
    FinishIfAnimating,
    Finish,
    Start,
}

#[repr(i32)]
#[derive(PartialEq, Eq)]
pub enum Candidate {
    Skip,
    Shown,
    EmptyAfterReplacement,
}

#[repr(i32)]
enum Notify {
    Never,
    IfAnimationsEnabled,
    Always,
}

impl Notify {
    fn for_activity(force: bool, changed: bool, active: bool) -> Self {
        if force || changed {
            Self::Always
        } else if active {
            Self::IfAnimationsEnabled
        } else {
            Self::Never
        }
    }
}

#[repr(C)]
pub struct Update {
    group: Group,
    status: Status,
    speaking: Speaking,
    action_notify: Notify,
    speaking_notify: Notify,
    action_active: bool,
    speaking_active: bool,
}

#[repr(C)]
pub struct Paint {
    animation_left: i32,
    text_offset: i32,
    text_width: i32,
}

#[no_mangle]
pub extern "C" fn tdesktop_send_action_create() -> *mut State {
    Box::into_raw(Box::new(State::default()))
}

#[no_mangle]
pub unsafe extern "C" fn tdesktop_send_action_destroy(state: *mut State) {
    drop(Box::from_raw(state));
}

#[no_mangle]
pub unsafe extern "C" fn tdesktop_send_action_record(
    state: *mut State,
    user: usize,
    now: i64,
    kind: i32,
    progress: i32,
) {
    let state = &mut *state;
    match kind {
        TYPING => {
            state.typing.insert(user, now + ACTIVITY_DURATION);
        }
        SPEAKING => {
            state.speaking.insert(user, now + ACTIVITY_DURATION);
        }
        PLAY_GAME
            if state
                .actions
                .get(&user)
                .is_some_and(|action| action.kind != PLAY_GAME && action.until > now) => {}
        _ => {
            let duration = if kind == PLAY_GAME {
                GAME_DURATION
            } else {
                ACTIVITY_DURATION
            };
            state.actions.insert(
                user,
                Action {
                    kind,
                    until: now + duration,
                    _progress: progress,
                },
            );
        }
    }
}

#[no_mangle]
pub unsafe extern "C" fn tdesktop_send_action_clear(
    state: *mut State,
    user: usize,
    clock: extern "C" fn() -> i64,
) -> i64 {
    let state = &mut *state;
    let mut now = 0;
    if let Some(until) = state.typing.get_mut(&user) {
        now = clock();
        *until = now;
    }
    if let Some(action) = state.actions.get_mut(&user) {
        if now == 0 {
            now = clock();
        }
        action.until = now;
    }
    now
}

#[no_mangle]
pub unsafe extern "C" fn tdesktop_send_action_update(
    state: *mut State,
    now: i64,
    force: bool,
    context: *mut c_void,
    is_speaking: extern "C" fn(*mut c_void) -> bool,
    show_action: extern "C" fn(*mut c_void, usize, i32) -> Candidate,
) -> Update {
    let state = &mut *state;
    let typing_count = state.typing.len();
    state.typing.retain(|_, until| now < *until);
    let speaking_count = state.speaking.len();
    state.speaking.retain(|_, until| now < *until);
    let action_count = state.actions.len();
    state.actions.retain(|_, action| now < action.until);

    let was_speaking = is_speaking(context);
    let action_changed = typing_count != state.typing.len() || action_count != state.actions.len();
    let speaking_changed = speaking_count != state.speaking.len();
    let speaking_empty = state.speaking.is_empty();
    let mut status = Status::Keep;
    let mut speaking = Speaking::FinishIfAnimating;
    let mut group = Group {
        size: GroupSize::None,
        count: 0,
        first: 0,
        last: 0,
    };
    if force || action_changed || speaking_changed {
        if !state.typing.is_empty() {
            group = Group::from_users(&state.typing);
            status = Status::Typing;
        } else if state.actions.is_empty() {
            status = Status::Finish;
        } else {
            let selected = state
                .actions
                .iter()
                .map(|(&user, action)| show_action(context, user, action.kind))
                .find(|&candidate| candidate != Candidate::Skip);
            if selected == Some(Candidate::Shown) {
                status = Status::Action;
            } else {
                group = Group::from_users(&state.actions);
                status = Status::Game;
            }
        }
        speaking = if speaking_empty {
            Speaking::Finish
        } else {
            Speaking::Start
        };
    } else if !speaking_empty {
        speaking = Speaking::Keep;
    }
    let action_active = !state.typing.is_empty() || !state.actions.is_empty();
    let speaking_active = !speaking_empty || was_speaking;
    Update {
        group,
        status,
        speaking,
        action_notify: Notify::for_activity(force, action_changed, action_active),
        speaking_notify: Notify::for_activity(force, speaking_changed, speaking_active),
        action_active,
        speaking_active,
    }
}

#[no_mangle]
pub extern "C" fn tdesktop_send_action_paint(available: i32, left: i32, width: i32) -> Paint {
    let extra = if left != 0 { width * 2 } else { 0 };
    let animation_left = if available < left + extra { 0 } else { left };
    let (text_offset, text_width) = if animation_left == 0 {
        (width, available - if left != 0 { extra } else { width })
    } else {
        (0, available)
    };
    Paint {
        animation_left,
        text_offset,
        text_width,
    }
}
