use std::ffi::c_void;

type Predicate = unsafe extern "C" fn(*const c_void, usize) -> u8;

// The caller owns the callback context for the duration of this synchronous call.
#[no_mangle]
pub unsafe extern "C" fn tdesktop_cloud_theme_find(
    count: usize,
    context: *const c_void,
    matches: Predicate,
) -> usize {
    (0..count)
        .find(|&index| unsafe { matches(context, index) != 0 })
        .unwrap_or(count)
}

// Bit 0 represents Dark and bit 1 represents Light.
#[no_mangle]
pub unsafe extern "C" fn tdesktop_cloud_theme_same_settings(
    was: u8,
    now: u8,
    context: *const c_void,
    equal: Predicate,
) -> u8 {
    u8::from(
        was == now
            && (0..2).all(|variant| {
                was & (1 << variant) == 0 || unsafe { equal(context, variant) != 0 }
            }),
    )
}

#[no_mangle]
pub extern "C" fn tdesktop_cloud_theme_gift_accent_fallback(
    dark: bool,
    has_outgoing_accent: bool,
    has_message_colors: bool,
) -> u8 {
    u8::from(!dark && !has_outgoing_accent && !has_message_colors)
}

#[repr(u8)]
pub enum Update {
    Ignore,
    Document,
    Settings,
}

#[no_mangle]
pub extern "C" fn tdesktop_cloud_theme_update(
    current_id: u64,
    current_document: u64,
    incoming_id: u64,
    incoming_document: u64,
    has_settings: bool,
) -> Update {
    if incoming_id != current_id {
        Update::Ignore
    } else if incoming_document != 0 && incoming_document != current_document {
        Update::Document
    } else if has_settings {
        Update::Settings
    } else {
        Update::Ignore
    }
}

#[no_mangle]
pub extern "C" fn tdesktop_cloud_theme_install_id(
    id: u64,
    has_document: bool,
    has_emoticon: bool,
) -> u64 {
    if has_document || has_emoticon {
        id
    } else {
        0
    }
}

#[no_mangle]
pub extern "C" fn tdesktop_cloud_theme_emoji_update_limit(testing: bool) -> i32 {
    if testing {
        1 << 20
    } else {
        1
    }
}

#[no_mangle]
pub extern "C" fn tdesktop_cloud_theme_testing_variants(
    has_dark_accent: bool,
    has_accent: bool,
    dark: bool,
) -> u8 {
    // Each pair of bits encodes one operation, in order. Both operations
    // can select Dark, and both read the same unprefixed palette values.
    let first = u8::from(has_dark_accent);
    let second = if !has_accent {
        0
    } else if dark {
        1
    } else {
        2
    };
    first | (second << 2)
}

#[no_mangle]
pub unsafe extern "C" fn tdesktop_cloud_theme_testing_color(data: *const u16, size: usize) -> i32 {
    if size < 6 || data.is_null() {
        return -1;
    }
    let prefix = unsafe { std::slice::from_raw_parts(data, 6) };
    let mut rgb = 0;
    for &unit in prefix {
        let digit = match unit {
            0x30..=0x39 => unit - 0x30,
            0x41..=0x46 => unit - 0x41 + 10,
            0x61..=0x66 => unit - 0x61 + 10,
            _ => return -1,
        };
        rgb = (rgb << 4) | i32::from(digit);
    }
    rgb
}
