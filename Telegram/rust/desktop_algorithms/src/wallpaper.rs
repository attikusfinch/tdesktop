/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/

use std::ffi::c_char;
use std::slice;

#[repr(C)]
pub struct WallpaperText {
    data: *const u16,
    size: usize,
}

impl WallpaperText {
    // The caller keeps the UTF-16 buffer alive throughout the FFI call.
    unsafe fn units(&self) -> &[u16] {
        if self.size == 0 {
            &[]
        } else {
            unsafe { slice::from_raw_parts(self.data, self.size) }
        }
    }
}

#[repr(C)]
pub struct WallpaperRgb {
    red: i32,
    green: i32,
    blue: i32,
}

#[derive(Default)]
#[repr(C)]
pub struct WallpaperColors {
    rgb: [u32; 4],
    count: u32,
}

#[repr(C)]
pub struct WallpaperUrlSettings {
    colors: WallpaperColors,
    intensity: i32,
    rotation: i32,
    blurred: u8,
}

#[repr(C)]
pub struct WallpaperPresentation {
    gradient_rotation: i32,
    share_colors: u8,
    share_intensity: u8,
    share_rotation: u8,
}

fn parse_colors(text: &[u16]) -> Option<WallpaperColors> {
    let count = match text.len() {
        6 => 1,
        13 => 2,
        20 => 3,
        27 => 4,
        _ => return None,
    };
    let mut result = WallpaperColors {
        count,
        ..Default::default()
    };
    for (index, chunk) in text.chunks(7).enumerate() {
        if let Some(&separator) = chunk.get(6) {
            if separator != u16::from(b'~') && !(count == 2 && separator == u16::from(b'-')) {
                return None;
            }
        }
        let mut rgb = 0;
        for &digit in &chunk[..6] {
            rgb = (rgb << 4) | char::from_u32(u32::from(digit))?.to_digit(16)?;
        }
        result.rgb[index] = rgb;
    }
    Some(result)
}

#[no_mangle]
pub unsafe extern "C" fn tdesktop_wallpaper_parse_colors(text: WallpaperText) -> WallpaperColors {
    parse_colors(unsafe { text.units() }).unwrap_or_default()
}

#[no_mangle]
pub unsafe extern "C" fn tdesktop_wallpaper_url_settings(
    mode: WallpaperText,
    candidates: *const WallpaperText,
    count: usize,
    intensity: i32,
    rotation: i32,
    default_intensity: i32,
) -> WallpaperUrlSettings {
    let candidates = if count == 0 {
        &[]
    } else {
        unsafe { slice::from_raw_parts(candidates, count) }
    };
    let colors = candidates
        .iter()
        .find_map(|text| parse_colors(unsafe { text.units() }))
        .unwrap_or_default();
    let blurred = unsafe { mode.units() }
        .split(|&unit| unit == u16::from(b'+') || unit == u16::from(b' '))
        .any(|token| {
            token
                .iter()
                .copied()
                .eq(b"blur".iter().copied().map(u16::from))
        });
    WallpaperUrlSettings {
        colors,
        intensity: if (-100..=100).contains(&intensity) {
            intensity
        } else {
            default_intensity
        },
        rotation: rotation.clamp(0, 315) / 45 * 45,
        blurred: u8::from(blurred),
    }
}

#[no_mangle]
pub unsafe extern "C" fn tdesktop_wallpaper_encode_colors(
    rgb: *const WallpaperRgb,
    count: usize,
    output: *mut c_char,
) -> usize {
    const HEX: &[u8; 16] = b"0123456789abcdef";
    if count == 0 {
        return 0;
    }
    let colors = unsafe { slice::from_raw_parts(rgb, count) };
    let output = unsafe { slice::from_raw_parts_mut(output.cast::<u8>(), count * 7) };
    let separator = if count > 2 { b'~' } else { b'-' };
    for (rgb, chunk) in colors.iter().zip(output.chunks_exact_mut(7)) {
        for (value, digits) in [rgb.red, rgb.green, rgb.blue]
            .into_iter()
            .zip(chunk[..6].chunks_exact_mut(2))
        {
            digits[0] = HEX[(value / 16).clamp(0, 15) as usize];
            digits[1] = HEX[(value % 16).clamp(0, 15) as usize];
        }
        chunk[6] = separator;
    }
    output.len() - 1
}

#[no_mangle]
pub unsafe extern "C" fn tdesktop_wallpaper_mtp_colors(
    rgb: *const u32,
    present: u8,
) -> WallpaperColors {
    let mut result = WallpaperColors::default();
    let rgb = unsafe { slice::from_raw_parts(rgb, result.rgb.len()) };
    for (index, &color) in rgb.iter().enumerate() {
        if present & (1 << index) == 0 {
            break;
        }
        result.rgb[index] = color;
        result.count += 1;
    }
    result
}

#[no_mangle]
pub extern "C" fn tdesktop_wallpaper_presentation(
    count: usize,
    intensity: i32,
    rotation: i32,
    pattern: u8,
) -> WallpaperPresentation {
    WallpaperPresentation {
        gradient_rotation: if count < 3 { rotation } else { 0 },
        share_colors: u8::from(pattern != 0 && count != 0),
        share_intensity: u8::from(pattern != 0 && intensity != 0),
        share_rotation: u8::from(count == 2 && rotation != 0),
    }
}
