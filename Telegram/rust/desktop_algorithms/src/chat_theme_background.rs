use std::ffi::c_int;

#[repr(C)]
pub struct Rotation {
    angle: c_int,
    progress: f64,
}

#[no_mangle]
pub extern "C" fn td_chat_theme_rotation(count: usize, rotation: c_int, add: c_int) -> Rotation {
    if count < 3 {
        return Rotation {
            angle: rotation,
            progress: 1.0,
        };
    }
    let doubled = (rotation + add) % 720;
    let halfway = doubled % 2 != 0;
    Rotation {
        angle: ((if halfway { doubled - 45 } else { doubled }) / 2) % 360,
        progress: if halfway { 0.5 } else { 1.0 },
    }
}

#[no_mangle]
pub extern "C" fn td_chat_theme_next_rotation(rotation: c_int) -> c_int {
    (rotation + 675) % 720
}

#[repr(C)]
pub struct Preparation {
    read_image: bool,
    compose_pattern: bool,
    set_ratio: bool,
    dim: bool,
    check_mono: bool,
    blur: bool,
    gradient: bool,
    use_single_color: bool,
}

#[no_mangle]
pub extern "C" fn td_chat_theme_preparation(
    count: usize,
    pattern: bool,
    has_image: bool,
    dark: bool,
    dimming: c_int,
    blurred: bool,
    generate: bool,
) -> Preparation {
    Preparation {
        read_image: pattern || count == 0,
        compose_pattern: pattern && has_image && count < 2,
        set_ratio: (pattern && has_image) || count == 0,
        dim: has_image && !pattern && dark && dimming > 0,
        check_mono: count < 2,
        blur: has_image && !pattern && blurred,
        gradient: generate && count > 1,
        use_single_color: count == 1,
    }
}

#[repr(C)]
pub struct Composition {
    tiled: bool,
    regenerate: bool,
    soft_light: bool,
    black_overlay: bool,
    waiting: bool,
    symbols: bool,
}

#[no_mangle]
pub extern "C" fn td_chat_theme_composition(
    pattern: bool,
    tile: bool,
    image: bool,
    gradient: bool,
    add: c_int,
    opacity: f64,
    symbols: bool,
) -> Composition {
    Composition {
        tiled: pattern || tile || !image,
        regenerate: gradient && add != 0,
        soft_light: opacity >= 0.0,
        black_overlay: opacity < 0.0 && opacity > -1.0,
        waiting: pattern && !image && opacity < 0.0,
        symbols: pattern && symbols,
    }
}

#[repr(C)]
pub struct Rect {
    x: c_int,
    y: c_int,
    width: c_int,
    height: c_int,
}

#[repr(C)]
pub struct Rects {
    from: Rect,
    to: Rect,
}

#[no_mangle]
pub extern "C" fn td_chat_theme_crop(fw: c_int, fh: c_int, iw: c_int, ih: c_int) -> Rects {
    let horizontal = (iw as u64).wrapping_mul(fh as u64) > (ih as u64).wrapping_mul(fw as u64);
    let (fill, fixed_fill, image, fixed_image) = if horizontal {
        (fw, fh, iw, ih)
    } else {
        (fh, fw, ih, iw)
    };
    let scale = f64::from(fixed_fill) / f64::from(fixed_image);
    let mut take = (f64::from(fill) / scale).ceil() as c_int;
    if take > image {
        take = image;
    } else if image % 2 != take % 2 {
        take += 1;
    }
    let scaled = f64::from(take) * scale;
    let rect = |offset, extent, fixed| {
        if horizontal {
            Rect {
                x: offset,
                y: 0,
                width: extent,
                height: fixed,
            }
        } else {
            Rect {
                x: 0,
                y: offset,
                width: fixed,
                height: extent,
            }
        }
    };
    Rects {
        from: rect((image - take) / 2, take, fixed_image),
        to: rect(
            ((f64::from(fill) - scaled) / 2.0) as c_int,
            scaled.ceil() as c_int,
            fixed_fill,
        ),
    }
}

#[no_mangle]
pub extern "C" fn td_chat_theme_resize_action(
    valid_area: bool,
    cached: bool,
    gradient: bool,
    size_differs: bool,
    requested_differs: bool,
    timer_active: bool,
    pending: bool,
) -> c_int {
    if !valid_area {
        0
    } else if !cached && gradient {
        1
    } else if size_differs && (requested_differs || (!timer_active && !pending)) {
        2
    } else {
        0
    }
}

#[no_mangle]
pub extern "C" fn td_chat_theme_cache_action(valid: bool, matches: bool) -> c_int {
    if !valid {
        0
    } else if matches {
        2
    } else {
        1
    }
}

#[no_mangle]
pub extern "C" fn td_chat_theme_retry_delay(elapsed: i64) -> bool {
    elapsed < 1000
}

#[no_mangle]
pub extern "C" fn td_chat_theme_fade(gradient: bool, cached: bool, disabled: bool) -> bool {
    gradient && cached && !disabled
}

#[no_mangle]
pub extern "C" fn td_chat_theme_rotation_ready(
    saving: bool,
    fading: bool,
    timer_active: bool,
    cached: bool,
) -> bool {
    !saving && !fading && !timer_active && cached
}

#[no_mangle]
pub extern "C" fn td_chat_theme_can_generate_next(
    next_pending: bool,
    pending: bool,
    has_next: bool,
    count: usize,
) -> bool {
    !next_pending && !pending && !has_next && count >= 3
}

#[no_mangle]
pub extern "C" fn td_chat_theme_rotate(fading: bool, has_next: bool, same_size: bool) -> c_int {
    if fading || !has_next {
        0
    } else if same_size {
        2
    } else {
        1
    }
}

#[no_mangle]
pub extern "C" fn td_chat_theme_bubbles(count: usize, dark: bool) -> c_int {
    if count < 2 {
        0
    } else if dark {
        2
    } else {
        1
    }
}

#[no_mangle]
pub extern "C" fn td_chat_theme_tile_repeats(width: c_int, height: c_int) -> Rect {
    const MINIMUM: c_int = 512;
    let repeat = |size| (MINIMUM + size - 1) / size;
    let (x, y) = if width > 0 && height > 0 && (width < MINIMUM || height < MINIMUM) {
        (repeat(width), repeat(height))
    } else {
        (0, 0)
    };
    Rect {
        x,
        y,
        width: width * x,
        height: height * y,
    }
}

/// The caller supplies the premultiplied QImage buffer, including scanline padding.
#[no_mangle]
pub unsafe extern "C" fn td_chat_theme_straight_average(
    pixels: *const u32,
    width: usize,
    height: usize,
    stride: usize,
) -> u32 {
    if width == 0 || height == 0 {
        return 0;
    }
    let mut red = 0_u64;
    let mut green = 0_u64;
    let mut blue = 0_u64;
    let mut alpha = 0_u64;
    for y in 0..height {
        let row = unsafe { std::slice::from_raw_parts(pixels.add(y * stride), width) };
        for &pixel in row {
            red += u64::from((pixel >> 16) & 255);
            green += u64::from((pixel >> 8) & 255);
            blue += u64::from(pixel & 255);
            alpha += u64::from(pixel >> 24);
        }
    }
    if alpha == 0 {
        return 0;
    }
    let straight = |sum: u64| ((sum * 255 + alpha / 2) / alpha) as u32;
    let count = (width as u64) * (height as u64);
    let opacity = ((alpha + count / 2) / count) as u32;
    (opacity << 24) | (straight(red) << 16) | (straight(green) << 8) | straight(blue)
}

/// The caller supplies a detached, writable QImage buffer.
#[no_mangle]
pub unsafe extern "C" fn td_chat_theme_invert(pixels: *mut u32, count: usize) {
    if count == 0 {
        return;
    }
    for pixel in unsafe { std::slice::from_raw_parts_mut(pixels, count) } {
        *pixel = (*pixel >> 24) * 0x01010101;
    }
}

#[no_mangle]
pub extern "C" fn td_chat_theme_preprocess_crop(width: c_int, height: c_int) -> Rect {
    if i64::from(width) > 40 * i64::from(height) {
        let cropped = 40 * height;
        Rect {
            x: (width - cropped) / 2,
            y: 0,
            width: cropped,
            height,
        }
    } else if i64::from(height) > 40 * i64::from(width) {
        let cropped = 40 * width;
        Rect {
            x: 0,
            y: (height - cropped) / 2,
            width,
            height: cropped,
        }
    } else {
        Rect {
            x: 0,
            y: 0,
            width,
            height,
        }
    }
}

/// The caller supplies the nonempty, tightly packed image buffer.
#[no_mangle]
pub unsafe extern "C" fn td_chat_theme_is_mono(pixels: *const u32, count: usize) -> bool {
    let pixels = unsafe { std::slice::from_raw_parts(pixels, count) };
    let first = pixels[0];
    pixels.iter().all(|&pixel| pixel == first)
}
