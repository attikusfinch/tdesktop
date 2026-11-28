/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
const MIN_CANVAS_ZOOM: f64 = 1.0;
const MAX_CANVAS_ZOOM: f64 = 8.0;
const MIN_ITEM_ZOOM: f64 = 0.1;
const MAX_ITEM_ZOOM: f64 = 10.0;
const EPSILON: f64 = 0.0001;
const MAX_FRAME_DELTA: i64 = 64;
const SMOOTH_TAU: f64 = 60.0;

#[repr(C)]
pub struct CanvasChange {
    target: f64,
    apply: bool,
    haptic: bool,
}

#[repr(C)]
pub struct ItemChange {
    scale: f64,
    ratio: f64,
    apply: bool,
}

#[repr(C)]
pub struct Point {
    x: f64,
    y: f64,
}

#[repr(C)]
pub struct Step {
    zoom: f64,
    animating: bool,
}

#[repr(C)]
pub struct Fit {
    zoom: f64,
    ratio_w: f64,
    ratio_h: f64,
}

#[no_mangle]
pub extern "C" fn tdesktop_editor_zoom_wheel(steps: f64, fine: bool) -> f64 {
    let base: f64 = if fine { 1.015 } else { 1.15 };
    base.powf(steps)
}

#[no_mangle]
pub extern "C" fn tdesktop_editor_zoom_canvas(
    current: f64,
    factor: f64,
    at_limit: bool,
) -> CanvasChange {
    let raw = current * factor;
    let target = raw.clamp(MIN_CANVAS_ZOOM, MAX_CANVAS_ZOOM);
    let unchanged = (target - current).abs() < EPSILON;
    let pushing_past_limit = (factor > 1.0 && raw > MAX_CANVAS_ZOOM + EPSILON)
        || (factor < 1.0 && raw < MIN_CANVAS_ZOOM - EPSILON);
    CanvasChange {
        target,
        apply: !unchanged,
        haptic: unchanged && pushing_past_limit && !at_limit,
    }
}

#[no_mangle]
pub extern "C" fn tdesktop_editor_zoom_item(old_scale: f64, factor: f64) -> ItemChange {
    let scale = (old_scale * factor).clamp(MIN_ITEM_ZOOM, MAX_ITEM_ZOOM);
    if (scale - old_scale).abs() < EPSILON {
        return ItemChange {
            scale,
            ratio: 1.0,
            apply: false,
        };
    }
    ItemChange {
        scale,
        ratio: scale / old_scale,
        apply: true,
    }
}

#[no_mangle]
pub extern "C" fn tdesktop_editor_zoom_item_position(
    center: Point,
    pos: Point,
    ratio: f64,
) -> Point {
    Point {
        x: center.x + (pos.x - center.x) * ratio,
        y: center.y + (pos.y - center.y) * ratio,
    }
}

#[no_mangle]
pub extern "C" fn tdesktop_editor_zoom_item_haptic(
    factor: f64,
    applied: bool,
    at_limit: bool,
) -> bool {
    !applied && (factor - 1.0).abs() > EPSILON && !at_limit
}

#[no_mangle]
pub extern "C" fn tdesktop_editor_zoom_step(shown: f64, target: f64, elapsed: i64) -> Step {
    let delta = elapsed.clamp(0, MAX_FRAME_DELTA) as f64;
    let ratio = 1.0 - (-delta / SMOOTH_TAU).exp();
    let next = shown + (target - shown) * ratio;
    let finished = (next - target).abs() < EPSILON;
    Step {
        zoom: if finished { target } else { next },
        animating: !finished,
    }
}

#[no_mangle]
pub extern "C" fn tdesktop_editor_zoom_fit(
    width: i32,
    height: i32,
    rotated_width: i32,
    rotated_height: i32,
    flipped: bool,
) -> Fit {
    let ratio_w = f64::from(width) / f64::from(rotated_width) * if flipped { -1.0 } else { 1.0 };
    let ratio_h = f64::from(height) / f64::from(rotated_height);
    Fit {
        zoom: (ratio_w.abs() + ratio_h.abs()) / 2.0,
        ratio_w,
        ratio_h,
    }
}
