/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
use std::ffi::c_void;

const COLORS: [u32; 3] = [0xff000000, 0x4c000000, 0xffffffff];

const fn country_code(code: &[u8; 2]) -> u32 {
    ((code[0] as u32) << 16) | code[1] as u32
}

const FAHRENHEIT_COUNTRIES: [u32; 5] = [
    country_code(b"US"),
    country_code(b"BS"),
    country_code(b"KY"),
    country_code(b"LR"),
    country_code(b"BZ"),
];

#[repr(C)]
pub struct Size {
    width: f64,
    height: f64,
}

#[repr(C)]
pub struct Layout {
    left: f64,
    top: f64,
    scale: f64,
    radius: f64,
    emoji_size: f64,
    emoji_left: f64,
    emoji_top: f64,
    text_left: f64,
    text_width: f64,
}

#[no_mangle]
pub extern "C" fn tdesktop_editor_weather_celsius(
    has_saved: bool,
    saved: bool,
    country: u32,
) -> bool {
    if has_saved {
        saved
    } else {
        !FAHRENHEIT_COUNTRIES.contains(&country)
    }
}

#[no_mangle]
pub extern "C" fn tdesktop_editor_weather_temperature(celsius: f64, in_celsius: bool) -> f64 {
    if in_celsius {
        celsius
    } else {
        celsius * 9.0 / 5.0 + 32.0
    }
}

#[no_mangle]
pub extern "C" fn tdesktop_editor_weather_dark_text(red: f64, green: f64, blue: f64) -> bool {
    0.2126 * red + 0.7152 * green + 0.0722 * blue > 0.705
}

#[no_mangle]
pub extern "C" fn tdesktop_editor_weather_color(index: u32) -> u32 {
    COLORS.get(index as usize).copied().unwrap_or(COLORS[0])
}

#[no_mangle]
pub extern "C" fn tdesktop_editor_weather_next_color(index: u32) -> u32 {
    tdesktop_editor_weather_color(index.saturating_add(1))
}

struct Content {
    emoji_size: f64,
    margin: f64,
    text_left: f64,
    full_width: f64,
}

fn content(height: f64, text_width: i32, has_emoji: bool) -> Content {
    let emoji_size = height * 2.0 / 3.0;
    let margin = 2.0 * (height / 5.0);
    let gap = height / 5.0;
    let text_left = margin + if has_emoji { emoji_size + gap } else { 0.0 };
    Content {
        emoji_size,
        margin,
        text_left,
        full_width: text_left + f64::from(text_width) + margin,
    }
}

#[no_mangle]
pub extern "C" fn tdesktop_editor_weather_size(
    density: f64,
    text_width: i32,
    has_emoji: bool,
) -> Size {
    let height = 36.0 * density;
    let full_width = content(height, text_width, has_emoji).full_width;
    Size {
        width: if full_width < height {
            height
        } else {
            full_width
        },
        height,
    }
}

#[no_mangle]
pub extern "C" fn tdesktop_editor_weather_layout(
    width: f64,
    height: f64,
    x: f64,
    y: f64,
    rect_width: f64,
    rect_height: f64,
    text_width: i32,
    has_emoji: bool,
) -> Layout {
    let scale = rect_width / width;
    let scaled_height = height * scale;
    let content = content(height, text_width, has_emoji);
    Layout {
        left: x + (rect_width - content.full_width * scale) / 2.0,
        top: y + (rect_height - scaled_height) / 2.0,
        scale,
        radius: 0.2 * height,
        emoji_size: content.emoji_size,
        emoji_left: content.margin,
        emoji_top: (height - content.emoji_size) / 2.0,
        text_left: content.text_left,
        text_width: width - content.text_left - content.margin,
    }
}

const LEFT_BUTTON: u32 = 0;
const HANDLING: u32 = 1;
const DRAG_THRESHOLD_PASSED: u32 = 2;

#[no_mangle]
pub extern "C" fn tdesktop_editor_weather_clicked(
    pressed_selected: bool,
    context: *mut c_void,
    read: extern "C" fn(*mut c_void, u32) -> bool,
) -> bool {
    pressed_selected
        && read(context, LEFT_BUTTON)
        && !read(context, HANDLING)
        && !read(context, DRAG_THRESHOLD_PASSED)
}
