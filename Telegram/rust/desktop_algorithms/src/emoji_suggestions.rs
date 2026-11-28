use std::ffi::c_void;

#[repr(u8)]
pub enum Key {
    Other,
    Enter,
    Tab,
    Previous,
    Next,
}

#[repr(u8)]
enum Action {
    Ignore,
    Trigger,
    SelectAndTrigger,
    Move,
}

#[repr(C)]
pub struct KeyResult {
    selected: i32,
    action: Action,
}

#[repr(C)]
pub struct Layout {
    width: i32,
    scroll_max: i32,
}

// -1 skips lookup, 0 requests prefix matches, and 1 requests exact matches.
// The caller supplies Qt's lowercase classification of the UTF-16 code unit.
#[no_mangle]
pub extern "C" fn tdesktop_emoji_suggestions_query(length: usize, colon: bool, lower: bool) -> i32 {
    if length == 0 {
        return -1;
    }
    i32::from(!colon || (length <= 2 && !lower))
}

#[no_mangle]
pub extern "C" fn tdesktop_emoji_suggestions_custom_enabled(
    has_rows: bool,
    suggest_custom: bool,
    suggest_animated: bool,
) -> bool {
    has_rows && suggest_custom && suggest_animated
}

#[no_mangle]
pub extern "C" fn tdesktop_emoji_suggestions_requires_permission(
    premium: bool,
    premium_emoji: bool,
) -> bool {
    !premium && premium_emoji
}

/// The caller supplies a readable array of count opaque emoji identities.
/// Identities are compared without dereferencing them.
#[no_mangle]
pub unsafe extern "C" fn tdesktop_emoji_suggestions_match(
    originals: *const *const c_void,
    count: usize,
    original: *const c_void,
) -> i32 {
    if count == 0 {
        return -1;
    }
    let originals = unsafe { std::slice::from_raw_parts(originals, count) };
    originals
        .iter()
        .position(|&candidate| candidate == original)
        .map_or(-1, |index| index as i32)
}

#[no_mangle]
pub extern "C" fn tdesktop_emoji_suggestions_selection(index: i32, count: i32) -> i32 {
    if (0..count).contains(&index) {
        index
    } else {
        -1
    }
}

#[no_mangle]
pub extern "C" fn tdesktop_emoji_suggestions_key(key: Key, selected: i32, count: i32) -> KeyResult {
    let valid = tdesktop_emoji_suggestions_selection(selected, count) >= 0;
    let (action, selected) = match key {
        Key::Enter => (Action::Trigger, selected),
        Key::Tab if valid => (Action::Trigger, selected),
        Key::Tab => (Action::SelectAndTrigger, 0),
        Key::Next if count > 0 => (Action::Move, if valid { (selected + 1) % count } else { 0 }),
        Key::Previous if count > 0 && selected >= 0 => {
            (Action::Move, if valid { selected - 1 } else { -1 })
        }
        _ => (Action::Ignore, selected),
    };
    KeyResult { selected, action }
}

#[no_mangle]
pub extern "C" fn tdesktop_emoji_suggestions_hit(x: i32, one_width: i32, count: i32) -> i32 {
    if x < 0 {
        return -1;
    }
    tdesktop_emoji_suggestions_selection(x / one_width, count)
}

#[no_mangle]
pub extern "C" fn tdesktop_emoji_suggestions_layout(
    count: i32,
    one_width: i32,
    scrolled_width: i32,
) -> Layout {
    let full_width = count * one_width;
    let width = if count > 7 {
        scrolled_width
    } else {
        full_width
    };
    Layout {
        width,
        scroll_max: (full_width - width).max(0),
    }
}

#[no_mangle]
pub extern "C" fn tdesktop_emoji_suggestions_selection_scroll(
    selected: i32,
    count: i32,
    max: i32,
) -> i32 {
    let selected_max = count - 3;
    max * (selected.max(1) - 1).min(selected_max) / selected_max
}

#[no_mangle]
pub extern "C" fn tdesktop_emoji_suggestions_wheel(
    current: i32,
    max: i32,
    rtl: bool,
    angle_x: i32,
    angle_y: i32,
    pixel_x: i32,
    pixel_y: i32,
) -> i32 {
    let delta = |pixel, angle| if pixel != 0 { pixel } else { angle };
    if angle_x != 0 {
        tdesktop_emoji_suggestions_drag(current, max, !rtl, delta(pixel_x, angle_x))
    } else if angle_y != 0 {
        (current - delta(pixel_y, angle_y)).clamp(0, max)
    } else {
        current
    }
}

#[no_mangle]
pub extern "C" fn tdesktop_emoji_suggestions_drag(
    start: i32,
    max: i32,
    rtl: bool,
    delta: i32,
) -> i32 {
    let delta = if rtl { -delta } else { delta };
    (start + delta).clamp(0, max)
}

#[no_mangle]
pub extern "C" fn tdesktop_emoji_suggestions_start_drag(
    pressed: i32,
    max: i32,
    distance: i32,
    threshold: i32,
) -> bool {
    pressed >= 0 && max > 0 && distance >= threshold
}
