/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
const ANIMATED_MAX_SIDE: i32 = 854;
const ANIMATED_MIN_DURATION: i64 = 1000;

#[repr(i32)]
pub enum Crop {
    Keep,
    Copy,
    Expand,
}

#[repr(i32)]
pub enum Mask {
    None,
    Ellipse,
    RoundedRect,
}

#[repr(C)]
pub struct AnimatedGeometry {
    width: i32,
    height: i32,
    scale_x: f64,
    scale_y: f64,
}

#[no_mangle]
pub extern "C" fn tdesktop_editor_photo_crop(valid: bool, contained: bool) -> Crop {
    if !valid {
        Crop::Keep
    } else if contained {
        Crop::Copy
    } else {
        Crop::Expand
    }
}

#[no_mangle]
pub extern "C" fn tdesktop_editor_photo_mask(
    enabled: bool,
    rectangular: bool,
    ellipse: bool,
) -> Mask {
    if !enabled || rectangular {
        Mask::None
    } else if ellipse {
        Mask::Ellipse
    } else {
        Mask::RoundedRect
    }
}

#[no_mangle]
pub extern "C" fn tdesktop_editor_photo_mask_radius(
    width: f64,
    height: f64,
    multiplier: f64,
) -> f64 {
    width.min(height) * multiplier
}

#[no_mangle]
pub extern "C" fn tdesktop_editor_photo_animated_geometry(
    width: f64,
    height: f64,
    max_side: i32,
) -> AnimatedGeometry {
    if width <= 0.0 || height <= 0.0 {
        return AnimatedGeometry {
            width: 0,
            height: 0,
            scale_x: 0.0,
            scale_y: 0.0,
        };
    }
    let max_side = f64::from(if max_side == 0 {
        ANIMATED_MAX_SIDE
    } else {
        max_side
    });
    let fit = (max_side / width).min(max_side / height).min(1.0);
    let target_width = ((width * fit) as i32 & !1).max(2);
    let target_height = ((height * fit) as i32 & !1).max(2);
    AnimatedGeometry {
        width: target_width,
        height: target_height,
        scale_x: f64::from(target_width) / width,
        scale_y: f64::from(target_height) / height,
    }
}

#[no_mangle]
pub extern "C" fn tdesktop_editor_photo_animated_duration(longest: i64, max_duration: i64) -> i64 {
    let duration = longest.max(ANIMATED_MIN_DURATION);
    if max_duration == 0 {
        duration
    } else {
        duration.min(max_duration)
    }
}
