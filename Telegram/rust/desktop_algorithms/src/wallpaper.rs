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

const VERSION_TAG: u32 = i32::MAX as u32;
const VERSION: u32 = 1;
const FIXED_RECORD_SIZE: usize = 56;
const HEADER_BEFORE_SLUG: usize = 28;
const ABSENT_COLOR: u32 = u32::MAX;
const CUSTOM_ID: u64 = legacy_id(-1);
const DEFAULT_FLAG: u32 = 1 << 1;

const fn legacy_id(id: i32) -> u64 {
    0xffff_ffff_0000_0000 | (id as u32 as u64)
}

const IDS: [u64; 12] = [
    legacy_id(-999),
    legacy_id(-666),
    legacy_id(-665),
    legacy_id(-664),
    legacy_id(-2),
    CUSTOM_ID,
    legacy_id(0),
    5947530738516623361,
    5778236420632084488,
    5945087215657811969,
    5933856211186221059,
    legacy_id(105),
];

#[no_mangle]
pub extern "C" fn tdesktop_wallpaper_builtin_id(kind: u8) -> u64 {
    IDS.get(usize::from(kind)).copied().unwrap_or(0)
}

#[no_mangle]
pub extern "C" fn tdesktop_wallpaper_classify_id(id: u64) -> u8 {
    match IDS.iter().position(|&candidate| candidate == id) {
        Some(11) => 7, // Historical alias for the second default.
        Some(kind) => kind as u8,
        None => u8::MAX,
    }
}

#[no_mangle]
pub extern "C" fn tdesktop_wallpaper_is_cloud_id(id: u64) -> u8 {
    u8::from(!IDS[..7].contains(&id) && id != IDS[11])
}

#[no_mangle]
pub extern "C" fn tdesktop_wallpaper_legacy_id(id: i32) -> u64 {
    legacy_id(id)
}

#[no_mangle]
pub extern "C" fn tdesktop_wallpaper_legacy_id_flags(id: u64) -> u32 {
    if id == CUSTOM_ID {
        0
    } else {
        DEFAULT_FLAG
    }
}

#[no_mangle]
pub extern "C" fn tdesktop_wallpaper_legacy_flags(flags: u32) -> u32 {
    ((flags & 1) << 2) | (flags & 2) | ((flags & 8) >> 3) | ((flags & 16) >> 1)
}

#[derive(Default)]
#[repr(C)]
pub struct WallpaperPersistence {
    id: u64,
    access_hash: u64,
    owner_id: u64,
    flags: u32,
    intensity: i32,
    rotation: i32,
    blurred: u32,
}

#[repr(C)]
pub struct WallpaperDecoded {
    fields: WallpaperPersistence,
    colors: WallpaperColors,
    slug_offset: usize,
    slug_size: usize,
}

struct WallpaperReader<'a> {
    bytes: &'a [u8],
    offset: usize,
}

impl<'a> WallpaperReader<'a> {
    fn take(&mut self, size: usize) -> Option<&'a [u8]> {
        let end = self.offset.checked_add(size)?;
        let bytes = self.bytes.get(self.offset..end)?;
        self.offset = end;
        Some(bytes)
    }

    fn u32(&mut self) -> Option<u32> {
        Some(u32::from_be_bytes(self.take(4)?.try_into().ok()?))
    }

    fn u64(&mut self) -> Option<u64> {
        Some(u64::from_be_bytes(self.take(8)?.try_into().ok()?))
    }

    fn slug(&mut self) -> Option<(usize, usize)> {
        let size = self.u32()?;
        if size == u32::MAX {
            return Some((0, 0));
        }
        if size % 2 != 0 {
            return None;
        }
        let offset = self.offset;
        self.take(size as usize)?;
        Some((offset, size as usize))
    }

    fn at_end(&self) -> bool {
        self.offset == self.bytes.len()
    }
}

fn decode_persistence(bytes: &[u8]) -> Option<WallpaperDecoded> {
    let mut reader = WallpaperReader { bytes, offset: 0 };
    let mut fields = WallpaperPersistence {
        id: reader.u64()?,
        access_hash: reader.u64()?,
        ..Default::default()
    };
    let tag = reader.u32()?;
    let mut colors = WallpaperColors::default();
    let (slug_offset, slug_size);
    if tag == VERSION_TAG {
        // The native reader consumes the version without testing its value.
        reader.u32()?;
        fields.flags = reader.u32()?;
        (slug_offset, slug_size) = reader.slug()?;
        fields.blurred = u32::from(reader.u32()? == 1);
        colors.count = reader.u32()?;
        for rgb in colors.rgb.get_mut(..colors.count as usize)? {
            *rgb = reader.u32()?;
            if *rgb == ABSENT_COLOR {
                return None;
            }
        }
        fields.intensity = reader.u32()? as i32;
        fields.rotation = reader.u32()? as i32;
        fields.owner_id = reader.u64()?;
    } else {
        fields.flags = tdesktop_wallpaper_legacy_flags(tag);
        (slug_offset, slug_size) = reader.slug()?;
        fields.blurred = (reader.u32()? >> 1) & 1;
        let rgb = reader.u32()?;
        if rgb != ABSENT_COLOR {
            colors.rgb[0] = rgb;
            colors.count = 1;
        }
        fields.intensity = reader.u32()? as i32;
        if !reader.at_end() {
            fields.owner_id = u64::from(reader.u32()?);
        }
        if !reader.at_end() {
            fields.owner_id |= u64::from(reader.u32()?) << 32;
        }
    }
    (-100..=100)
        .contains(&fields.intensity)
        .then_some(WallpaperDecoded {
            fields,
            colors,
            slug_offset,
            slug_size,
        })
}

#[no_mangle]
pub unsafe extern "C" fn tdesktop_wallpaper_decode(
    data: *const u8,
    size: usize,
    output: *mut WallpaperDecoded,
) -> u8 {
    if size == 0 {
        return 0;
    }
    let bytes = unsafe { slice::from_raw_parts(data, size) };
    let Some(decoded) = decode_persistence(bytes) else {
        return 0;
    };
    unsafe { output.write(decoded) };
    1
}

#[no_mangle]
pub unsafe extern "C" fn tdesktop_wallpaper_encode(
    fields: &WallpaperPersistence,
    slug: WallpaperText,
    rgb: *const u32,
    count: usize,
    output: *mut u8,
    capacity: usize,
) -> usize {
    // Qt_5_1 has a 32-bit byte count. A stream write failure leaves its prefix intact.
    let oversized_slug = slug.size > u32::MAX as usize / 2;
    let required = if oversized_slug {
        HEADER_BEFORE_SLUG
    } else if let Some(size) = slug
        .size
        .checked_mul(2)
        .and_then(|size| size.checked_add(FIXED_RECORD_SIZE))
        .and_then(|size| size.checked_add(count.checked_mul(4)?))
    {
        size
    } else {
        return 0;
    };
    if output.is_null() {
        return required;
    }
    if capacity < required {
        return 0;
    }
    let output = unsafe { slice::from_raw_parts_mut(output, required) };
    let mut offset = 0;
    let mut append = |bytes: &[u8]| {
        let end = offset + bytes.len();
        output[offset..end].copy_from_slice(bytes);
        offset = end;
    };
    append(&fields.id.to_be_bytes());
    append(&fields.access_hash.to_be_bytes());
    append(&VERSION_TAG.to_be_bytes());
    append(&VERSION.to_be_bytes());
    append(&fields.flags.to_be_bytes());
    if oversized_slug {
        return offset;
    }
    let units = unsafe { slug.units() };
    let slug_size = if slug.data.is_null() {
        u32::MAX
    } else {
        (units.len() * 2) as u32
    };
    append(&slug_size.to_be_bytes());
    for unit in units {
        append(&unit.to_be_bytes());
    }
    append(&fields.blurred.to_be_bytes());
    append(&(count as u32).to_be_bytes());
    let colors = if count == 0 {
        &[]
    } else {
        unsafe { slice::from_raw_parts(rgb, count) }
    };
    for color in colors {
        append(&color.to_be_bytes());
    }
    append(&fields.intensity.to_be_bytes());
    append(&fields.rotation.to_be_bytes());
    append(&fields.owner_id.to_be_bytes());
    offset
}
