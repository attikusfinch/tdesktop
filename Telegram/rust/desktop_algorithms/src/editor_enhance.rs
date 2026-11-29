/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
use std::slice;

const SIDE: usize = 4;
const TILE_COUNT: usize = SIDE * SIDE;
const LEVELS: usize = 256;

#[repr(C)]
pub struct Tile {
    cdf: [u8; LEVELS],
    cdf_min: u8,
    cdf_max: u8,
}

const _: [(); LEVELS + 2] = [(); std::mem::size_of::<Tile>()];
const _: [(); 1] = [(); std::mem::align_of::<Tile>()];

fn rgb(pixel: u32) -> [u8; 3] {
    [(pixel >> 16) as u8, (pixel >> 8) as u8, pixel as u8]
}

fn cumulative(mut histogram: [usize; LEVELS], area: usize) -> Tile {
    let limit = ((1.25 * area as f32 / LEVELS as f32) as usize).max(1);
    let mut excess = 0;
    for count in &mut histogram {
        let clipped = (*count).min(limit);
        excess += *count - clipped;
        *count = clipped;
    }
    let share = excess / LEVELS;
    let remainder = excess % LEVELS;
    let mut sum = 0;
    let cdf = std::array::from_fn(|i| {
        sum += histogram[i] + share + usize::from(i < remainder);
        ((255.0 * sum as f32 / area as f32) as i32).clamp(0, 255) as u8
    });
    Tile {
        cdf_min: cdf.iter().copied().find(|&value| value != 0).unwrap_or(0),
        cdf_max: cdf[LEVELS - 1],
        cdf,
    }
}

/// # Safety
/// Width and height must be at least four. The caller supplies aligned,
/// initialized pixel rows and a disjoint, writable array of TILE_COUNT tiles.
/// Stride is in pixels and must be at least width.
#[no_mangle]
pub unsafe extern "C" fn tg_editor_enhance_prepare(
    pixels: *const u32,
    width: i32,
    height: i32,
    stride: usize,
    tiles: *mut Tile,
) {
    let tile_width = width as usize / SIDE;
    let tile_height = height as usize / SIDE;
    let area = tile_width * tile_height;
    for ty in 0..SIDE {
        for tx in 0..SIDE {
            let mut histogram = [0; LEVELS];
            for y in ty * tile_height..(ty + 1) * tile_height {
                let row = unsafe {
                    slice::from_raw_parts(pixels.add(y * stride + tx * tile_width), tile_width)
                };
                for &pixel in row {
                    let [red, green, blue] = rgb(pixel);
                    histogram[usize::from(red.max(green).max(blue))] += 1;
                }
            }
            unsafe { tiles.add(ty * SIDE + tx).write(cumulative(histogram, area)) };
        }
    }
}

fn tile_position(pixel: usize, extent: usize) -> (usize, f32) {
    let position = (pixel as f32 + 0.5) / extent as f32;
    let coordinate = (position.clamp(0.125, 0.87499) - 0.125) * 4.0;
    let first = (coordinate.floor() as usize).min(2);
    (first, coordinate - first as f32)
}

fn lerp(from: f32, to: f32, fraction: f32) -> f32 {
    from + (to - from) * fraction
}

fn adjusted_pixel(
    pixel: u32,
    intensity: f32,
    normalized: &[[f32; LEVELS]; TILE_COUNT],
    (tx, fraction_x): (usize, f32),
    (ty, fraction_y): (usize, f32),
) -> u32 {
    let [red, green, blue] = rgb(pixel).map(|channel| f32::from(channel) / 255.0);
    let value = red.max(green).max(blue);
    let delta = value - red.min(green).min(blue);
    let saturation = if value > 1e-6 { delta / value } else { 0.0 };
    let hue = if delta > 0.0 {
        let sector = if value == red {
            (green - blue) / delta + if green < blue { 6.0 } else { 0.0 }
        } else if value == green {
            (blue - red) / delta + 2.0
        } else {
            (red - green) / delta + 4.0
        };
        sector / 6.0
    } else {
        0.0
    };
    let level = ((value * 255.0 + 0.5) as usize).min(255);
    let top_left = ty * SIDE + tx;
    let bottom_left = top_left + SIDE;
    let top = lerp(
        normalized[top_left][level],
        normalized[top_left + 1][level],
        fraction_x,
    );
    let bottom = lerp(
        normalized[bottom_left][level],
        normalized[bottom_left + 1][level],
        fraction_x,
    );
    let enhanced = lerp(top, bottom, fraction_y).clamp(0.0, 1.0);
    let saturation = lerp(saturation, (saturation * 1.2).min(1.0), intensity);
    let value = lerp(value, (enhanced * 1.1).min(1.0), intensity);

    let channels = if saturation > 0.0 {
        let sector = hue * 6.0;
        let fraction = sector - sector.floor();
        let p = value * (1.0 - saturation);
        let q = value * (1.0 - saturation * fraction);
        let t = value * (1.0 - saturation * (1.0 - fraction));
        match sector as i32 % 6 {
            0 => [value, t, p],
            1 => [q, value, p],
            2 => [p, value, t],
            3 => [p, q, value],
            4 => [t, p, value],
            _ => [value, p, q],
        }
    } else {
        [value; 3]
    };
    let [red, green, blue] =
        channels.map(|channel| ((channel * 255.0).round() as i32).clamp(0, 255) as u32);
    (pixel & 0xff00_0000) | (red << 16) | (green << 8) | blue
}

/// # Safety
/// Width and height must be positive. The caller supplies aligned, exclusively
/// writable and initialized pixel rows and a disjoint readable array of
/// TILE_COUNT initialized tiles. Stride is in pixels and must be at least width.
#[no_mangle]
pub unsafe extern "C" fn tg_editor_enhance_apply(
    pixels: *mut u32,
    width: i32,
    height: i32,
    stride: usize,
    tiles: *const Tile,
    amount: i32,
) {
    let tiles = unsafe { &*tiles.cast::<[Tile; TILE_COUNT]>() };
    let intensity = amount.clamp(0, 100) as f32 / 100.0;
    let normalized = tiles.each_ref().map(|tile| {
        let min = i32::from(tile.cdf_min);
        let range = i32::from(tile.cdf_max) - min;
        tile.cdf.map(|value| {
            if range > 0 {
                (i32::from(value) - min) as f32 / range as f32
            } else {
                f32::from(value) / 255.0
            }
        })
    });
    let (width, height) = (width as usize, height as usize);
    for y in 0..height {
        let row = unsafe { slice::from_raw_parts_mut(pixels.add(y * stride), width) };
        let vertical = tile_position(y, height);
        for (x, pixel) in row.iter_mut().enumerate() {
            *pixel = adjusted_pixel(
                *pixel,
                intensity,
                &normalized,
                tile_position(x, width),
                vertical,
            );
        }
    }
}
