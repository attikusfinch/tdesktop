/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
use std::ffi::c_char;

#[derive(Clone, Copy)]
#[repr(u8)]
pub enum Kind {
    Unknown,
    Sticker,
    Text,
    Shape,
    Image,
    Line,
    Message,
    Video,
    Link,
    Reaction,
    Location,
    Weather,
}

// Persisted grouping order, independent of scene stacking and insertion order.
const KINDS: &[(Kind, &[u8])] = &[
    (Kind::Sticker, b"sticker\0"),
    (Kind::Text, b"text\0"),
    (Kind::Shape, b"shape\0"),
    (Kind::Image, b"image\0"),
    (Kind::Line, b"line\0"),
    (Kind::Message, b"message\0"),
    (Kind::Video, b"video\0"),
    (Kind::Link, b"link\0"),
    (Kind::Reaction, b"reaction\0"),
    (Kind::Location, b"location\0"),
    (Kind::Weather, b"weather\0"),
];

/// The caller supplies a live byte buffer of the given length.
#[no_mangle]
pub unsafe extern "C" fn tdesktop_editor_scene_draft_kind(
    data: *const c_char,
    size: usize,
) -> Kind {
    if size == 0 {
        return Kind::Unknown;
    }
    let bytes = unsafe { std::slice::from_raw_parts(data.cast::<u8>(), size) };
    KINDS
        .iter()
        .find(|(_, name)| &name[..name.len() - 1] == bytes)
        .map_or(Kind::Unknown, |(kind, _)| *kind)
}

#[no_mangle]
pub extern "C" fn tdesktop_editor_scene_draft_kind_name(kind: Kind) -> *const c_char {
    match kind {
        Kind::Unknown => b"\0".as_ptr().cast(),
        _ => KINDS[kind as usize - 1].1.as_ptr().cast(),
    }
}

#[no_mangle]
pub extern "C" fn tdesktop_editor_scene_draft_kind_at(index: usize) -> Kind {
    KINDS.get(index).map_or(Kind::Unknown, |(kind, _)| *kind)
}

#[no_mangle]
pub extern "C" fn tdesktop_editor_scene_draft_include(normal: bool, action: bool) -> bool {
    normal && !action
}

#[no_mangle]
pub extern "C" fn tdesktop_editor_scene_draft_has_file(index: i32) -> bool {
    index >= 0
}

#[no_mangle]
pub extern "C" fn tdesktop_editor_scene_draft_video_source(
    has_path: bool,
    has_content: bool,
) -> bool {
    has_path || has_content
}

#[repr(C)]
pub struct ParseDefaults {
    unit: f64,
    dark: i32,
    caption_above: bool,
    preview: bool,
}

static PARSE_DEFAULTS: ParseDefaults = ParseDefaults {
    unit: 1.0,
    dark: -1,
    caption_above: true,
    preview: true,
};

#[no_mangle]
pub extern "C" fn tdesktop_editor_scene_draft_parse_defaults() -> *const ParseDefaults {
    &PARSE_DEFAULTS
}

#[no_mangle]
pub extern "C" fn tdesktop_editor_scene_draft_has_placement(size: usize) -> bool {
    size >= 7
}

#[no_mangle]
pub extern "C" fn tdesktop_editor_scene_draft_flipped(value: i32) -> bool {
    value == 1
}

#[no_mangle]
pub extern "C" fn tdesktop_editor_scene_draft_style(value: i32) -> i32 {
    if (0..=3).contains(&value) {
        value
    } else {
        0
    }
}

#[no_mangle]
pub extern "C" fn tdesktop_editor_scene_draft_dark(value: i32) -> i32 {
    match value {
        ..=-1 => -1,
        1 => 1,
        _ => 0,
    }
}

#[no_mangle]
pub extern "C" fn tdesktop_editor_scene_draft_max_z(current: f64, z: f64) -> f64 {
    // std::max retains its first operand on ties or unordered comparisons.
    if current < z {
        z
    } else {
        current
    }
}

#[repr(C)]
pub struct FingerprintPlacement {
    bytes: [u8; 41],
}

#[no_mangle]
pub extern "C" fn tdesktop_editor_scene_draft_fingerprint_placement(
    rotation: f64,
    scale: f64,
    z: f64,
    size: f64,
    aspect_ratio: f64,
    flipped: bool,
) -> FingerprintPlacement {
    let mut bytes = [0; 41];
    for (chunk, value) in
        bytes[..40]
            .chunks_exact_mut(8)
            .zip([rotation, scale, size, aspect_ratio, z])
    {
        chunk.copy_from_slice(&value.to_ne_bytes());
    }
    bytes[40] = u8::from(flipped);
    FingerprintPlacement { bytes }
}

#[no_mangle]
pub extern "C" fn tdesktop_editor_scene_draft_fingerprint_dark(present: bool, dark: bool) -> u8 {
    if present {
        1 + u8::from(dark)
    } else {
        0
    }
}
