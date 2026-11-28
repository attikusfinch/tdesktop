use std::ffi::c_void;

#[repr(u8)]
pub enum Apply {
    Close,
    Set,
    Confirm,
}

#[no_mangle]
pub extern "C" fn td_chat_theme_apply(found: bool, changed: bool, taken: bool) -> Apply {
    if !found || !changed {
        Apply::Close
    } else if taken {
        Apply::Confirm
    } else {
        Apply::Set
    }
}

#[no_mangle]
pub extern "C" fn td_chat_theme_select(found: bool, pressed: bool, current: bool) -> bool {
    found && pressed && !current
}

#[no_mangle]
pub extern "C" fn td_chat_theme_matches(has_key: bool, reset: bool, same_token: bool) -> bool {
    (!has_key && reset) || same_token
}

// Drive each source synchronously. Qt materializes entries and attaches their
// subscriptions before advancing to the next source.
#[repr(u8)]
pub enum Source {
    Reset,
    Initial,
    Gift,
    Standard,
}

#[no_mangle]
pub extern "C-unwind" fn td_chat_theme_build(
    context: *mut c_void,
    visit: extern "C-unwind" fn(*mut c_void, Source),
) {
    for source in [
        Source::Reset,
        Source::Initial,
        Source::Gift,
        Source::Standard,
    ] {
        visit(context, source);
    }
}

#[no_mangle]
pub extern "C" fn td_chat_theme_mode(dark: bool) -> Mode {
    if dark {
        Mode::Dark
    } else {
        Mode::Light
    }
}

#[repr(u8)]
pub enum Mode {
    Light,
    Dark,
}

#[no_mangle]
pub extern "C" fn td_chat_theme_include(
    initial_source: bool,
    same_as_initial: bool,
    empty: bool,
    has_settings: bool,
) -> bool {
    (initial_source || !same_as_initial) && !empty && has_settings
}

#[no_mangle]
pub extern "C" fn td_chat_theme_next_x(left: i32, width: i32, gap: i32) -> i32 {
    left + width + gap
}

#[no_mangle]
pub extern "C" fn td_chat_theme_full_width(next_x: i32, gap: i32, right: i32) -> i32 {
    next_x - gap + right
}

#[no_mangle]
pub extern "C" fn td_chat_theme_initial_left(content: i32, center: i32) -> i32 {
    content / 2 - center
}

#[no_mangle]
pub extern "C" fn td_chat_theme_inner_left(content: i32, inner: i32, requested: i32) -> i32 {
    let skip = content - inner;
    if skip >= 0 {
        skip / 2
    } else {
        requested.clamp(skip, 0)
    }
}

#[no_mangle]
pub extern "C" fn td_chat_theme_load_more(content: i32, left: i32, gifts_end: i32) -> bool {
    gifts_end - (content - left) < content
}

#[no_mangle]
pub extern "C" fn td_chat_theme_gift_boundary(current: i32, next_x: i32, initial: bool) -> i32 {
    if initial {
        current
    } else {
        next_x
    }
}

#[no_mangle]
pub extern "C" fn td_chat_theme_wheel_delta(ax: i32, ay: i32, px: i32, py: i32) -> i32 {
    if ax != 0 {
        if px != 0 {
            px
        } else {
            ax
        }
    } else if ay != 0 {
        if py != 0 {
            py
        } else {
            ay
        }
    } else {
        0
    }
}

#[no_mangle]
pub extern "C" fn td_chat_theme_entry_top(reset: bool, top: i32, gap: i32) -> i32 {
    if reset {
        top
    } else {
        gap
    }
}

#[repr(u8)]
pub enum InitialChoice {
    Keep,
    Reset,
    PeerToken,
}

#[no_mangle]
pub extern "C" fn td_chat_theme_initial_choice(
    before_subscription: bool,
    peer_empty: bool,
    choice_empty: bool,
) -> InitialChoice {
    if before_subscription && peer_empty {
        InitialChoice::Reset
    } else if !before_subscription && !peer_empty && choice_empty {
        InitialChoice::PeerToken
    } else {
        InitialChoice::Keep
    }
}
