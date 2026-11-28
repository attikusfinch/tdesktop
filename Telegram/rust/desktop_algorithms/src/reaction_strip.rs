/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
use std::ffi::c_int;

const HOVER_SCALE: f64 = 1.24;
const HOVER_DURATION: c_int = 200;

#[repr(i32)]
pub enum Frame {
    None,
    Appear,
    Select,
}

#[repr(C)]
pub struct Hover {
    from: f64,
    to: f64,
    duration: c_int,
}

#[repr(C)]
pub struct Target {
    size: c_int,
    scale: f64,
}

#[repr(C)]
pub struct Reset {
    reset_select: bool,
    clear_selection: bool,
    reset_appear: bool,
}

#[no_mangle]
pub extern "C" fn td_reaction_strip_index(index: c_int, count: usize) -> c_int {
    if index >= 0 && (index as usize) < count {
        index
    } else {
        -1
    }
}

#[repr(C)]
pub struct Selection {
    deselect: c_int,
    select: c_int,
    update_index: bool,
}

#[no_mangle]
pub extern "C" fn td_reaction_strip_selection(
    previous: c_int,
    next: c_int,
    count: usize,
) -> Selection {
    let update_index = previous != next;
    Selection {
        deselect: if update_index {
            td_reaction_strip_index(previous, count)
        } else {
            -1
        },
        select: td_reaction_strip_index(next, count),
        update_index,
    }
}

#[repr(C)]
pub struct Paint {
    draw: bool,
    allow_appear: bool,
    reset_hidden: bool,
    finish_select: bool,
}

#[no_mangle]
pub extern "C" fn td_reaction_strip_paint(visible: bool, inside: bool, hiding: bool) -> Paint {
    Paint {
        draw: visible,
        allow_appear: visible && !hiding && inside,
        reset_hidden: !visible && !hiding,
        finish_select: !hiding,
    }
}

#[no_mangle]
pub extern "C" fn td_reaction_strip_hover(selected: bool) -> Hover {
    Hover {
        from: td_reaction_strip_hover_scale(!selected),
        to: td_reaction_strip_hover_scale(selected),
        duration: HOVER_DURATION,
    }
}

#[no_mangle]
pub extern "C" fn td_reaction_strip_hover_scale(selected: bool) -> f64 {
    if selected {
        HOVER_SCALE
    } else {
        1.0
    }
}

#[no_mangle]
pub extern "C" fn td_reaction_strip_start_select(
    played: bool,
    appeared: bool,
    has_select: bool,
    selecting: bool,
    appearing: bool,
) -> bool {
    !played && appeared && has_select && !selecting && !appearing
}

#[no_mangle]
pub extern "C" fn td_reaction_strip_start_appear(
    has_appear: bool,
    played: bool,
    allowed: bool,
) -> bool {
    has_appear && !played && allowed
}

#[no_mangle]
pub extern "C" fn td_reaction_strip_frame(appearing: bool, select_available: bool) -> Frame {
    if appearing {
        Frame::Appear
    } else if select_available {
        Frame::Select
    } else {
        Frame::None
    }
}

#[no_mangle]
pub extern "C" fn td_reaction_strip_default(
    selected: bool,
    scaling: bool,
    has_select: bool,
    selecting: bool,
    appearing: bool,
) -> bool {
    has_select && !appearing && td_reaction_strip_only_main(selected, scaling, selecting)
}

#[no_mangle]
pub extern "C" fn td_reaction_strip_only_main(
    selected: bool,
    scaling: bool,
    selecting: bool,
) -> bool {
    !selected && !scaling && !selecting
}

#[no_mangle]
pub extern "C" fn td_reaction_strip_select_finished(
    played: bool,
    selecting: bool,
    selected: bool,
) -> bool {
    played && !selecting && !selected
}

#[no_mangle]
pub extern "C" fn td_reaction_strip_reset(
    keep_main: bool,
    selected: bool,
    appeared: bool,
) -> Reset {
    Reset {
        reset_select: !keep_main,
        clear_selection: !keep_main && selected,
        reset_appear: appeared != keep_main,
    }
}

#[no_mangle]
pub extern "C" fn td_reaction_strip_target(
    size: c_int,
    hovered_size: c_int,
    scale: f64,
    select_scale: f64,
) -> Target {
    let final_scale = scale * select_scale;
    if final_scale <= 1.0 {
        Target {
            size,
            scale: final_scale,
        }
    } else {
        Target {
            size: hovered_size,
            scale: final_scale / HOVER_SCALE,
        }
    }
}
