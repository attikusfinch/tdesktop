/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#[repr(C)]
#[derive(Default)]
pub struct Rect {
    x: i32,
    y: i32,
    width: i32,
    height: i32,
}

/// # Safety
/// On a valid layout, all pixel bytes through the last row must be readable
/// in one allocation and remain immutable for this call. Stride padding may
/// be uninitialized or absent after the last pixel. Size is Qt's reported size.
#[no_mangle]
pub unsafe extern "C" fn tdesktop_image_opaque_bounds(
    pixels: *const u8,
    size: usize,
    stride: usize,
    width: i32,
    height: i32,
) -> Rect {
    if pixels.is_null() || width <= 0 || height <= 0 {
        return Rect::default();
    }
    const PIXEL_BYTES: usize = std::mem::size_of::<u32>();
    let Some(row_bytes) = (width as usize).checked_mul(PIXEL_BYTES) else {
        return Rect::default();
    };
    let Some(span) = ((height - 1) as usize)
        .checked_mul(stride)
        .and_then(|offset| offset.checked_add(row_bytes))
    else {
        return Rect::default();
    };
    if stride < row_bytes || span > size || span > isize::MAX as usize {
        return Rect::default();
    }

    // Borrow only the pixels actually visited by the scan, including on
    // external images whose final row ends before the nominal stride.
    let has_pixel = |x: i32, y: i32| {
        let offset = y as usize * stride + x as usize * PIXEL_BYTES;
        unsafe { pixels.add(offset).cast::<u32>().read_unaligned() != 0 }
    };
    let row_has_content = |y| (0..width).any(|x| has_pixel(x, y));

    let mut top = 0;
    while top != height && !row_has_content(top) {
        top += 1;
    }
    if top == height {
        return Rect::default();
    }
    let mut bottom = height - 1;
    while bottom > top && !row_has_content(bottom) {
        bottom -= 1;
    }
    let mut left = width;
    let mut right = -1;
    for y in top..=bottom {
        let mut x = 0;
        while x < left && !has_pixel(x, y) {
            x += 1;
        }
        left = left.min(x);
        x = width - 1;
        while x > right && !has_pixel(x, y) {
            x -= 1;
        }
        right = right.max(x);
    }
    Rect {
        x: left,
        y: top,
        width: right - left + 1,
        height: bottom - top + 1,
    }
}
