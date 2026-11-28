/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#[repr(C)]
pub struct Geometry {
    content_height: i32,
    top: i32,
    resize: bool,
}

#[repr(i32)]
pub enum Show {
    Skip,
    Open,
    Reverse,
}

#[repr(i32)]
pub enum Hover {
    Ignore,
    Enter,
    Leave,
}

#[repr(i32)]
pub enum Opacity {
    Pending,
    Hidden,
    Shown,
}

const HIDE_TIMEOUT_MS: i32 = 300;

#[no_mangle]
pub extern "C" fn tdesktop_tabbed_panel_geometry(
    drop_down: bool,
    parent_height: i32,
    anchor: i32,
    padding: i32,
    margins: i32,
    ratio: f64,
    min_height: i32,
    max_height: i32,
    current_height: i32,
) -> Geometry {
    let available_height = if drop_down {
        parent_height - anchor
    } else {
        anchor
    } - margins;
    let scaled_height = ratio * f64::from(available_height);
    assert!(!scaled_height.is_nan());
    let wanted = scaled_height.round() as i32;
    let content_height = margins + (wanted - padding).clamp(min_height, max_height);
    Geometry {
        content_height,
        top: if drop_down {
            anchor
        } else {
            anchor - padding - content_height
        },
        resize: content_height != current_height,
    }
}

#[no_mangle]
pub extern "C" fn tdesktop_tabbed_panel_right(
    parent_width: i32,
    right: i32,
    inner_width: i32,
    left_pad: i32,
    right_pad: i32,
) -> i32 {
    let width = inner_width + left_pad + right_pad;
    (parent_width - right.max(width)).max(0)
}

#[no_mangle]
pub extern "C" fn tdesktop_tabbed_panel_reposition(
    old_anchor: i32,
    old_right: i32,
    anchor: i32,
    right: i32,
) -> bool {
    old_anchor != anchor || old_right != right
}

#[no_mangle]
pub extern "C" fn tdesktop_tabbed_panel_can_hide(hidden: bool, blocked: bool) -> bool {
    !hidden && !blocked
}

#[no_mangle]
pub extern "C" fn tdesktop_tabbed_panel_toggle_show(
    hidden: bool,
    hiding: bool,
    deferred: bool,
) -> bool {
    hidden || hiding || deferred
}

#[no_mangle]
pub extern "C" fn tdesktop_tabbed_panel_show(
    finish_hide: bool,
    hidden: bool,
    hiding: bool,
) -> Show {
    if finish_hide {
        Show::Skip
    } else if hidden {
        Show::Open
    } else if hiding {
        Show::Reverse
    } else {
        Show::Skip
    }
}

#[no_mangle]
pub extern "C" fn tdesktop_tabbed_panel_hover(click_only: bool, enter: bool, leave: bool) -> Hover {
    match (click_only, enter, leave) {
        (true, _, _) => Hover::Ignore,
        (false, true, _) => Hover::Enter,
        (false, false, true) => Hover::Leave,
        _ => Hover::Ignore,
    }
}

#[no_mangle]
pub extern "C" fn tdesktop_tabbed_panel_opacity(
    opacity_animating: bool,
    hiding: bool,
    show_animating: bool,
) -> Opacity {
    match (opacity_animating, hiding, show_animating) {
        (true, _, _) | (false, false, true) => Opacity::Pending,
        (false, true, _) => Opacity::Hidden,
        (false, false, false) => Opacity::Shown,
    }
}

#[no_mangle]
pub extern "C" fn tdesktop_tabbed_panel_leave_delay(
    blocked: bool,
    animating: bool,
    external: bool,
    disabled: bool,
) -> i32 {
    if blocked {
        -2
    } else if animating {
        -1
    } else if !external || disabled {
        HIDE_TIMEOUT_MS
    } else {
        0
    }
}

#[no_mangle]
pub extern "C" fn tdesktop_tabbed_panel_cursor_delay(inside: bool) -> i32 {
    if inside {
        -2
    } else {
        3000
    }
}

#[no_mangle]
pub extern "C" fn tdesktop_tabbed_panel_overlap(
    radius: i32,
    context: *const core::ffi::c_void,
    contains: extern "C" fn(*const core::ffi::c_void, i32, i32) -> bool,
) -> bool {
    contains(context, radius, 0) || contains(context, 0, radius)
}
