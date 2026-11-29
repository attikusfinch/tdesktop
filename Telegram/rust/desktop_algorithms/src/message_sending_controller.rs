/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
use std::ffi::c_void;

type ReadFlag = extern "C" fn(*const c_void) -> bool;
type ReadMedia = extern "C" fn(*const c_void, Media) -> bool;

#[repr(i32)]
pub enum Launch {
    Skip,
    TextFlight,
    Content,
}

#[repr(i32)]
#[derive(Clone, Copy)]
pub enum Media {
    Other,
    Text,
    Sticker,
    Gif,
}

#[repr(i32)]
pub enum Lift {
    Ignore,
    Active,
    Pending,
}

#[repr(C)]
pub struct RevealStart {
    lift: i32,
    held: i32,
}

#[no_mangle]
pub extern "C" fn tdesktop_sending_controller_blocked(
    disabled: bool,
    power_saving: ReadFlag,
) -> bool {
    disabled || power_saving(std::ptr::null())
}

#[no_mangle]
pub extern "C" fn tdesktop_sending_controller_pending_text(
    entry: *const c_void,
    has_field: ReadFlag,
) -> bool {
    !entry.is_null() && has_field(entry)
}

#[no_mangle]
pub extern "C" fn tdesktop_sending_controller_skip_emoji(
    isolated: bool,
    view: *const c_void,
    custom_only: ReadFlag,
) -> bool {
    isolated || custom_only(view)
}

#[no_mangle]
pub extern "C" fn tdesktop_sending_controller_launch(
    ready: bool,
    text_flight_only: bool,
    refused: bool,
) -> Launch {
    if ready {
        Launch::TextFlight
    } else if text_flight_only || refused {
        Launch::Skip
    } else {
        Launch::Content
    }
}

#[no_mangle]
pub extern "C" fn tdesktop_sending_controller_expected(
    kind: Media,
    item: *const c_void,
    empty_text: ReadFlag,
    matches: ReadMedia,
) -> bool {
    match kind {
        Media::Other => false,
        Media::Text => matches(item, kind),
        Media::Sticker | Media::Gif => empty_text(item) && matches(item, kind),
    }
}

#[no_mangle]
pub extern "C" fn tdesktop_sending_controller_too_wide(
    default_mode: bool,
    width: i32,
    limit: i32,
    item: *const c_void,
    has_media: ReadFlag,
) -> bool {
    default_mode && width > limit && !has_media(item)
}

#[no_mangle]
pub extern "C" fn tdesktop_sending_controller_held(lift: i32) -> i32 {
    -lift
}

#[no_mangle]
pub extern "C" fn tdesktop_sending_controller_reveal_start(
    pending_lift: i32,
    custom: bool,
) -> RevealStart {
    RevealStart {
        lift: if custom { pending_lift } else { 0 },
        held: tdesktop_sending_controller_held(pending_lift),
    }
}

#[no_mangle]
pub extern "C" fn tdesktop_sending_controller_lift(
    amount: i32,
    active: bool,
    custom: bool,
    pending: bool,
) -> Lift {
    if amount <= 0 {
        Lift::Ignore
    } else if active && custom {
        Lift::Active
    } else if !active && pending {
        Lift::Pending
    } else {
        Lift::Ignore
    }
}

#[no_mangle]
pub extern "C" fn tdesktop_sending_controller_add_lift(current: i32, amount: i32) -> i32 {
    current + amount
}

#[no_mangle]
pub extern "C" fn tdesktop_sending_controller_text_x(
    edge: i32,
    target_width: i32,
    rtl: bool,
) -> i32 {
    if rtl {
        edge - target_width
    } else {
        edge
    }
}

#[no_mangle]
pub extern "C" fn tdesktop_sending_controller_crop(
    width: i32,
    scaled_width: i32,
    progress: f64,
    threshold: f64,
) -> f64 {
    (f64::from(width - scaled_width) / 2. * (1. - (progress / threshold).clamp(0., 1.))).ceil()
}

#[no_mangle]
pub extern "C" fn tdesktop_sending_controller_alpha(progress: f64, threshold: f64) -> f64 {
    let divider = 1. - threshold;
    (divider - (1. - progress)) / divider
}

#[no_mangle]
pub extern "C" fn tdesktop_sending_controller_scale_offset(
    size: i32,
    scale: f64,
    remaining: f64,
) -> f64 {
    let size = f64::from(size);
    remaining * ((size - size * scale) / 2.)
}

#[no_mangle]
pub extern "C" fn tdesktop_sending_controller_bubble_bottom(
    bottom: i32,
    limit: i32,
    height: i32,
) -> i32 {
    bottom.min(limit).max(height)
}

#[no_mangle]
pub extern "C" fn tdesktop_sending_controller_create_overlay(
    progress: f64,
    threshold: f64,
    text: bool,
) -> bool {
    progress > threshold || text
}
