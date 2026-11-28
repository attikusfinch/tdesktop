/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/

use crate::wallpaper::tdesktop_wallpaper_is_cloud_id;
use std::slice;

#[repr(u8)]
pub enum WallpaperPreviewAction {
    CheckBoost,
    ApplyForMe,
    KeepOverlay,
    ShowOverlay,
}

#[repr(u8)]
pub enum WallpaperPreviewSource {
    Emoji,
    Upload,
    Existing,
}

#[repr(u8)]
pub enum WallpaperPreviewVariant {
    Original,
    Light,
    Dark,
}

#[repr(u8)]
pub enum WallpaperPreviewBoostKind {
    Custom,
    Theme,
}

#[repr(u8)]
pub enum WallpaperPreviewBoth {
    Apply,
    ShowPremium,
}

#[repr(C)]
pub struct WallpaperPreviewSize {
    width: i32,
    height: i32,
}

#[no_mangle]
pub unsafe extern "C" fn tdesktop_wallpaper_preview_cloud_slug(
    data: *const u16,
    size: usize,
) -> bool {
    if !(1..=255).contains(&size) {
        return false;
    }
    // The caller keeps the QString UTF-16 buffer alive across this call.
    unsafe { slice::from_raw_parts(data, size) }
        .iter()
        .all(|&unit| {
            u8::try_from(unit)
                .is_ok_and(|ch| ch.is_ascii_alphanumeric() || matches!(ch, b'.' | b'_' | b'-'))
        })
}

#[no_mangle]
pub extern "C" fn tdesktop_wallpaper_preview_variant(
    has_emoji: bool,
    dark: bool,
) -> WallpaperPreviewVariant {
    match (has_emoji, dark) {
        (false, _) => WallpaperPreviewVariant::Original,
        (true, false) => WallpaperPreviewVariant::Light,
        (true, true) => WallpaperPreviewVariant::Dark,
    }
}

#[no_mangle]
pub extern "C" fn tdesktop_wallpaper_preview_size(
    width: i32,
    height: i32,
    size: i32,
) -> WallpaperPreviewSize {
    let width = i64::from(width.max(1));
    let height = i64::from(height.max(1));
    let scaled = i64::from(size);
    WallpaperPreviewSize {
        width: if width > height {
            (width * scaled / height) as i32
        } else {
            size
        },
        height: if width > height {
            size
        } else {
            (height * scaled / width) as i32
        },
    }
}

#[no_mangle]
pub extern "C" fn tdesktop_wallpaper_preview_intensity(intensity: i32) -> i32 {
    intensity.clamp(0, 100)
}

#[no_mangle]
pub extern "C" fn tdesktop_wallpaper_preview_slider_intensity(value: f64) -> i32 {
    tdesktop_wallpaper_preview_intensity((value * 100.0).round() as i32)
}

#[no_mangle]
pub extern "C" fn tdesktop_wallpaper_preview_can_dim(
    has_peer: bool,
    has_image: bool,
    pattern: bool,
) -> bool {
    has_peer && has_image && !pattern
}

#[no_mangle]
pub extern "C" fn tdesktop_wallpaper_preview_dim_alpha(
    dimmed: bool,
    dark: bool,
    intensity: i32,
) -> i32 {
    if dimmed && dark {
        255 * tdesktop_wallpaper_preview_intensity(intensity) / 100
    } else {
        0
    }
}

#[no_mangle]
pub extern "C" fn tdesktop_wallpaper_preview_action(
    channel: bool,
    from_message: bool,
    premium_possible: bool,
    overlay: bool,
) -> WallpaperPreviewAction {
    if channel {
        WallpaperPreviewAction::CheckBoost
    } else if from_message || !premium_possible {
        WallpaperPreviewAction::ApplyForMe
    } else if overlay {
        WallpaperPreviewAction::KeepOverlay
    } else {
        WallpaperPreviewAction::ShowOverlay
    }
}

#[no_mangle]
pub extern "C" fn tdesktop_wallpaper_preview_both(premium: bool) -> WallpaperPreviewBoth {
    if premium {
        WallpaperPreviewBoth::Apply
    } else {
        WallpaperPreviewBoth::ShowPremium
    }
}

#[no_mangle]
pub extern "C" fn tdesktop_wallpaper_preview_source(
    channel: bool,
    has_emoji: bool,
    custom: bool,
) -> WallpaperPreviewSource {
    match (channel && has_emoji, custom) {
        (true, _) => WallpaperPreviewSource::Emoji,
        (false, true) => WallpaperPreviewSource::Upload,
        (false, false) => WallpaperPreviewSource::Existing,
    }
}

#[no_mangle]
pub extern "C" fn tdesktop_wallpaper_preview_boost_kind(
    has_emoji: bool,
) -> WallpaperPreviewBoostKind {
    if has_emoji {
        WallpaperPreviewBoostKind::Theme
    } else {
        WallpaperPreviewBoostKind::Custom
    }
}

#[no_mangle]
pub extern "C" fn tdesktop_wallpaper_preview_install(id: u64, current_id: u64) -> bool {
    id != current_id && tdesktop_wallpaper_is_cloud_id(id) != 0
}

#[no_mangle]
pub extern "C" fn tdesktop_wallpaper_preview_level_met(level: i32, required: i32) -> bool {
    level >= required
}
