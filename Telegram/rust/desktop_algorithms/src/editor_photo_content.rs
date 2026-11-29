/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
const EXPANSION_ROOM_RATIO: f64 = 0.7;
const MIN_ZOOM: f64 = 0.5;
const MAX_ZOOM: f64 = 4.0;

#[repr(C)]
pub struct Point {
    x: f64,
    y: f64,
}

#[repr(C)]
pub struct Rect {
    x: f64,
    y: f64,
    width: f64,
    height: f64,
}

#[no_mangle]
pub extern "C" fn tdesktop_editor_photo_content_target(
    full: Point,
    canvas: Rect,
    photo: Point,
    room: bool,
) -> Rect {
    let fit = if room {
        Point {
            x: full.x * EXPANSION_ROOM_RATIO,
            y: full.y * EXPANSION_ROOM_RATIO,
        }
    } else {
        full
    };
    let mut scale = 1.0;
    // Keep std::min's first operand on ties and unordered comparisons.
    for ratio in [fit.x / canvas.width, fit.y / canvas.height] {
        if ratio < scale {
            scale = ratio;
        }
    }
    let width = canvas.width * scale;
    let height = canvas.height * scale;
    Rect {
        x: -width / 2.0 - canvas.x * scale,
        y: -height / 2.0 - canvas.y * scale,
        width: photo.x * scale,
        height: photo.y * scale,
    }
}

#[no_mangle]
pub extern "C" fn tdesktop_editor_photo_content_restore_zoom(
    saved_width: f64,
    base_width: f64,
) -> f64 {
    (saved_width / base_width).clamp(MIN_ZOOM, MAX_ZOOM)
}

#[no_mangle]
pub extern "C" fn tdesktop_editor_photo_content_restore_shift(
    saved_center: Point,
    base_center: Point,
) -> Point {
    Point {
        x: saved_center.x - base_center.x,
        y: saved_center.y - base_center.y,
    }
}

#[no_mangle]
pub extern "C" fn tdesktop_editor_photo_content_media_rect(
    base_size: Point,
    base_center: Point,
    shift: Point,
    zoom: f64,
) -> Rect {
    let width = base_size.x * zoom;
    let height = base_size.y * zoom;
    Rect {
        x: (base_center.x + shift.x) - width / 2.0,
        y: (base_center.y + shift.y) - height / 2.0,
        width,
        height,
    }
}

#[no_mangle]
pub extern "C" fn tdesktop_editor_photo_content_display_rect(
    canvas_origin: Point,
    media: Rect,
    scale: f64,
) -> Rect {
    Rect {
        x: canvas_origin.x + media.x * scale,
        y: canvas_origin.y + media.y * scale,
        width: media.width * scale,
        height: media.height * scale,
    }
}

#[no_mangle]
pub extern "C" fn tdesktop_editor_photo_content_clamp_shift(
    base_center: Point,
    shift: Point,
    photo: Point,
) -> Point {
    Point {
        x: (base_center.x + shift.x).clamp(0.0, photo.x) - base_center.x,
        y: (base_center.y + shift.y).clamp(0.0, photo.y) - base_center.y,
    }
}

#[no_mangle]
pub extern "C" fn tdesktop_editor_photo_content_zoom(current: f64, factor: f64) -> f64 {
    (current * factor).clamp(MIN_ZOOM, MAX_ZOOM)
}

#[no_mangle]
pub extern "C" fn tdesktop_editor_photo_content_anchor_shift(
    point: Point,
    base_center: Point,
    shift: Point,
    ratio: f64,
) -> Point {
    let center_x = base_center.x + shift.x;
    let center_y = base_center.y + shift.y;
    let shifted_x = point.x - (point.x - center_x) * ratio;
    let shifted_y = point.y - (point.y - center_y) * ratio;
    Point {
        x: shifted_x - base_center.x,
        y: shifted_y - base_center.y,
    }
}

#[no_mangle]
pub extern "C" fn tdesktop_editor_photo_content_zoom_changed(current: f64, baseline: f64) -> bool {
    current != baseline
}
