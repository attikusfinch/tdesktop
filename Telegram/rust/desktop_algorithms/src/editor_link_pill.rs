/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
const DP_PER_WIDTH: f64 = 360.0;
const MIN_TEXT_SCALE: f64 = 0.4;

// Scene links have their own cycle without the Plain style.
const STYLE_COUNT: u8 = 4;

#[repr(C)]
pub struct Layout {
    width: f64,
    height: f64,
    text_scale: f64,
}

#[no_mangle]
pub extern "C" fn tdesktop_editor_link_pill_cycle_style(style: u8, reverse: bool) -> u8 {
    if style >= STYLE_COUNT {
        return u8::MAX;
    }
    let offset = if reverse { STYLE_COUNT - 1 } else { 1 };
    (style + offset) % STYLE_COUNT
}

#[no_mangle]
pub extern "C" fn tdesktop_editor_link_pill_density(canvas_width: i32) -> f64 {
    f64::from(canvas_width) / DP_PER_WIDTH
}

#[no_mangle]
pub extern "C" fn tdesktop_editor_link_pill_text_width(max_width: i32, fixed_width: f64) -> i32 {
    max_width.saturating_sub(fixed_width as i32).max(1)
}

#[no_mangle]
pub extern "C" fn tdesktop_editor_link_pill_should_split(
    text_width: i32,
    max_text_width: i32,
) -> bool {
    f64::from(text_width) * MIN_TEXT_SCALE > f64::from(max_text_width)
}

#[no_mangle]
pub extern "C" fn tdesktop_editor_link_pill_layout(
    fixed_width: f64,
    vertical_padding: f64,
    icon_height: f64,
    line_width: i32,
    unscaled_text_height: f64,
    max_text_width: i32,
    scale_text: bool,
) -> Layout {
    let text_scale = if scale_text && line_width > max_text_width {
        f64::from(max_text_width) / f64::from(line_width)
    } else {
        1.0
    };
    let text_height = unscaled_text_height * text_scale;
    let content_height = if icon_height < text_height {
        text_height
    } else {
        icon_height
    };
    Layout {
        width: fixed_width + f64::from(line_width) * text_scale,
        height: vertical_padding + content_height,
        text_scale,
    }
}
