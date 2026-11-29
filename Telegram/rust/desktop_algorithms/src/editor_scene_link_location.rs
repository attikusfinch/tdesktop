/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
const LINK_MAX_WIDTH_RATIO: f64 = 0.9;
const LOCATION_SIDE_MARGIN_DP: f64 = 58.0;

#[repr(C)]
pub struct Size {
    width: f64,
    height: f64,
}

#[repr(C)]
pub struct Coordinate {
    degrees: i32,
    minutes: i32,
    seconds: i32,
    negative: bool,
}

#[no_mangle]
pub extern "C" fn tdesktop_editor_link_cycle_style(style: u8, reverse: bool) -> u8 {
    const FRAMED: u8 = 0;
    const SEMI_TRANSPARENT: u8 = 1;
    const OPAQUE: u8 = 2;
    match (style, reverse) {
        (FRAMED, false) | (OPAQUE, true) => SEMI_TRANSPARENT,
        (SEMI_TRANSPARENT, false) | (FRAMED, true) => OPAQUE,
        (OPAQUE, false) | (SEMI_TRANSPARENT, true) => FRAMED,
        _ => u8::MAX,
    }
}

#[no_mangle]
pub extern "C" fn tdesktop_editor_pill_max_width(
    canvas_width: i32,
    density: f64,
    location: bool,
) -> i32 {
    let width = f64::from(canvas_width);
    if location {
        (width - LOCATION_SIDE_MARGIN_DP * density) as i32
    } else {
        (width * LINK_MAX_WIDTH_RATIO) as i32
    }
}

#[no_mangle]
pub extern "C" fn tdesktop_editor_pill_scaled_size(width: f64, height: f64, scale: f64) -> Size {
    Size {
        width: width * scale,
        height: height * scale,
    }
}

#[no_mangle]
pub extern "C" fn tdesktop_editor_pill_can_cycle(
    selected: bool,
    left_button: bool,
    handling: bool,
) -> bool {
    selected && left_button && !handling
}

#[no_mangle]
pub extern "C" fn tdesktop_editor_location_coordinate(value: f64) -> Coordinate {
    let negative = value < 0.0;
    let value = value.abs();
    let mut degrees = value.floor() as i32;
    let minutes_full = (value - f64::from(degrees)) * 60.0;
    let mut minutes = minutes_full.floor() as i32;
    let mut seconds = ((minutes_full - f64::from(minutes)) * 60.0).round() as i32;
    if seconds == 60 {
        seconds = 0;
        minutes = minutes.saturating_add(1);
    }
    if minutes == 60 {
        minutes = 0;
        degrees = degrees.saturating_add(1);
    }
    Coordinate {
        degrees,
        minutes,
        seconds,
        negative,
    }
}
