/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
use crate::editor_scene_text::tdesktop_editor_text_pixels;

const IDEAL_WIDTH_EXTRA: i32 = 2;

// Match std::min/std::max's first-operand behavior for unordered values.
fn short_side(width: f64, height: f64) -> f64 {
    if height < width {
        height
    } else {
        width
    }
}

fn max_first(value: f64, minimum: f64) -> f64 {
    if value < minimum {
        minimum
    } else {
        value
    }
}

#[repr(u8)]
pub enum FinishAction {
    None,
    Update,
    Create,
    Remove,
    Restore,
}

#[no_mangle]
pub extern "C" fn tdesktop_editor_text_edit_use_size_ratio(ratio: f64) -> bool {
    ratio > 0.0
}

#[no_mangle]
pub extern "C" fn tdesktop_editor_text_edit_prefs_font(ratio: f64, width: f64, height: f64) -> f64 {
    max_first(ratio * short_side(width, height), 1.0)
}

#[no_mangle]
pub extern "C" fn tdesktop_editor_text_edit_prefs_ratio(
    font_size: f64,
    width: f64,
    height: f64,
) -> f64 {
    let side = short_side(width, height);
    if side > 0.0 {
        font_size / side
    } else {
        0.0
    }
}

#[no_mangle]
pub extern "C" fn tdesktop_editor_text_edit_min_width(
    width: f64,
    height: f64,
    padding: i32,
    maximum: i32,
) -> i32 {
    ((short_side(width, height) * 0.16) as i32 - 2 * padding).clamp(1, maximum)
}

#[no_mangle]
pub extern "C" fn tdesktop_editor_text_edit_wrap_width(maximum: i32, floor: i32) -> i32 {
    maximum.max(floor)
}

#[no_mangle]
pub extern "C" fn tdesktop_editor_text_edit_width_changed(current: f64, target: i32) -> bool {
    current as i32 != target
}

#[no_mangle]
pub extern "C" fn tdesktop_editor_text_edit_width_floor(ideal: f64) -> i32 {
    ideal.ceil() as i32 + IDEAL_WIDTH_EXTRA
}

#[no_mangle]
pub extern "C" fn tdesktop_editor_text_edit_proxy_width(
    ideal: f64,
    empty: bool,
    placeholder: i32,
    minimum: i32,
    maximum: i32,
) -> i32 {
    let ideal = ideal.ceil() as i32;
    let ideal = if empty { ideal.max(placeholder) } else { ideal };
    (ideal + IDEAL_WIDTH_EXTRA).clamp(minimum, maximum)
}

#[no_mangle]
pub extern "C" fn tdesktop_editor_text_edit_min_shrink_font(width: f64, height: f64) -> f64 {
    max_first(short_side(width, height) * (1.0 / 50.0), 1.0)
}

#[no_mangle]
pub extern "C" fn tdesktop_editor_text_edit_can_shrink(font_size: f64, minimum: f64) -> bool {
    font_size > minimum
}

#[no_mangle]
pub extern "C" fn tdesktop_editor_text_edit_fits_height(
    measured: f64,
    width: f64,
    height: f64,
) -> bool {
    measured <= short_side(width, height) * (1.0 / 3.0)
}

#[no_mangle]
pub extern "C" fn tdesktop_editor_text_edit_shrink_font(font_size: f64, minimum: f64) -> f64 {
    max_first(font_size * 0.9, minimum)
}

#[no_mangle]
pub extern "C" fn tdesktop_editor_text_edit_apply_scale(scale: f64) -> bool {
    (scale - 1.0).abs() > 0.01
}

#[no_mangle]
pub extern "C" fn tdesktop_editor_text_edit_rotation(rotation: f64, flipped: bool) -> f64 {
    if flipped {
        -rotation
    } else {
        rotation
    }
}

#[no_mangle]
pub extern "C" fn tdesktop_editor_text_edit_focus_finish(
    focused: bool,
    has_finish: bool,
    in_panel: bool,
) -> bool {
    !focused && has_finish && !in_panel
}

#[no_mangle]
pub extern "C" fn tdesktop_editor_text_edit_current(captured: i32, current: i32) -> bool {
    captured == current
}

#[no_mangle]
pub extern "C" fn tdesktop_editor_text_edit_commit_on_focus_loss(empty: bool) -> bool {
    !empty
}

#[no_mangle]
pub extern "C" fn tdesktop_editor_text_edit_session_font(current: f64, fallback: f64) -> f64 {
    if current > 0.0 {
        current
    } else {
        fallback
    }
}

#[no_mangle]
pub extern "C" fn tdesktop_editor_text_edit_finish_action(
    save: bool,
    empty: bool,
    existing: bool,
) -> FinishAction {
    match (empty, existing, save) {
        (false, true, _) => FinishAction::Update,
        (false, false, _) => FinishAction::Create,
        (true, true, true) => FinishAction::Remove,
        (true, true, false) => FinishAction::Restore,
        (true, false, _) => FinishAction::None,
    }
}

#[no_mangle]
pub extern "C" fn tdesktop_editor_text_edit_zoom(zoom: f64) -> f64 {
    if zoom > 0.0 {
        zoom
    } else {
        1.0
    }
}

#[no_mangle]
pub extern "C" fn tdesktop_editor_text_edit_item_width(
    content_width: i32,
    handle_size: f64,
    zoom: f64,
) -> i32 {
    let inflate = (handle_size / zoom).ceil() as i32;
    tdesktop_editor_text_pixels(f64::from(content_width + inflate))
}
