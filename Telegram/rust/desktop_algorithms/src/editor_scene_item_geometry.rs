/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
use std::f64::consts::PI;

const MIN_SIZE_RATIO: f64 = 0.05;

#[repr(C)]
pub struct HandleRect {
    x: f64,
    y: f64,
    size: f64,
}

#[repr(C)]
pub struct Limits {
    min: i32,
    max: i32,
}

#[repr(C)]
pub struct Size {
    horizontal: f64,
    vertical: f64,
}

#[repr(C)]
pub struct Stretch {
    horizontal: f64,
    vertical: f64,
    aspect_ratio: f64,
}

fn vertical_minimum(minimum: i32, enabled: bool) -> f64 {
    if enabled {
        f64::from(minimum)
    } else {
        1.0
    }
}

#[no_mangle]
pub extern "C" fn tdesktop_editor_item_handle_rect(
    horizontal: f64,
    size: f64,
    left: bool,
) -> HandleRect {
    let center = (if left { -horizontal } else { horizontal }) / 2.0;
    HandleRect {
        x: center - size / 2.0,
        y: 0.0 - size / 2.0,
        size,
    }
}

#[no_mangle]
pub extern "C" fn tdesktop_editor_item_drag_threshold(
    x: i32,
    y: i32,
    pressed_x: i32,
    pressed_y: i32,
    distance: i32,
) -> bool {
    let dx = i64::from(x) - i64::from(pressed_x);
    let dy = i64::from(y) - i64::from(pressed_y);
    dx.abs() + dy.abs() >= i64::from(distance)
}

#[no_mangle]
pub extern "C" fn tdesktop_editor_item_size_limits(
    width: i32,
    height: i32,
    max_ratio: f64,
) -> Limits {
    let side = f64::from(width.max(height));
    Limits {
        min: ((side * MIN_SIZE_RATIO) as i32).max(1),
        max: ((side * max_ratio) as i32).max(1),
    }
}

#[no_mangle]
pub extern "C" fn tdesktop_editor_item_limit_width(horizontal: f64, limits: Limits) -> f64 {
    horizontal.clamp(f64::from(limits.min), f64::from(limits.max))
}

#[no_mangle]
pub extern "C" fn tdesktop_editor_item_aspect_size(
    horizontal: f64,
    aspect_ratio: f64,
    minimum: i32,
    vertical_minimum_enabled: bool,
) -> Size {
    let vertical = horizontal * aspect_ratio;
    let minimum = vertical_minimum(minimum, vertical_minimum_enabled);
    if vertical < minimum {
        Size {
            horizontal: minimum / aspect_ratio,
            vertical: minimum,
        }
    } else {
        Size {
            horizontal,
            vertical,
        }
    }
}

#[no_mangle]
pub extern "C" fn tdesktop_editor_item_stretch(
    horizontal: f64,
    vertical: f64,
    limits: Limits,
    vertical_minimum_enabled: bool,
    allow_below_minimum: bool,
) -> Stretch {
    let (min_horizontal, min_vertical) = if allow_below_minimum {
        (1.0, 1.0)
    } else {
        (
            f64::from(limits.min),
            vertical_minimum(limits.min, vertical_minimum_enabled),
        )
    };
    let max = f64::from(limits.max);
    let horizontal = horizontal.clamp(min_horizontal, max);
    let vertical = vertical.clamp(min_vertical, max);
    Stretch {
        horizontal,
        vertical,
        aspect_ratio: vertical / horizontal,
    }
}

#[no_mangle]
pub extern "C" fn tdesktop_editor_item_fits_minimum(
    horizontal: f64,
    vertical: f64,
    minimum: i32,
    vertical_minimum_enabled: bool,
) -> bool {
    horizontal >= f64::from(minimum)
        && vertical >= vertical_minimum(minimum, vertical_minimum_enabled)
}

#[no_mangle]
pub extern "C" fn tdesktop_editor_item_resize_width(
    x: f64,
    y: f64,
    left: bool,
    limits: Limits,
) -> f64 {
    let (x, y) = if left { (-x, -y) } else { (x, y) };
    let dx = (2.0 * x) as i32;
    let dy = (2.0 * y) as i32;
    f64::from(dx.max(dy).clamp(limits.min, limits.max))
}

#[no_mangle]
pub extern "C" fn tdesktop_editor_item_rotation(x: f64, y: f64, left: bool) -> f64 {
    let angle = (if left { 180.0 } else { 0.0 }) + (y.atan2(x) * 180.0 / PI);
    angle
        + if angle.abs() < 360.0 {
            0.0
        } else if angle < 0.0 {
            360.0
        } else {
            -360.0
        }
}
