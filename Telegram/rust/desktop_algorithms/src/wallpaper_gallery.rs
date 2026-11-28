/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
use std::{cmp::Reverse, slice};

const COLUMNS: usize = 3;

#[repr(C)]
pub struct GalleryPaper {
    id: u64,
    dark: bool,
    default_paper: bool,
    default_flag: bool,
    legacy1: bool,
    legacy2: bool,
    legacy3: bool,
}

#[repr(C)]
pub struct GalleryRange {
    first: usize,
    end: usize,
}

#[repr(C)]
pub struct GalleryCell {
    x: i32,
    y: i32,
}

#[no_mangle]
pub extern "C" fn tdesktop_wallpaper_gallery_visible(
    pattern: bool,
    colors: bool,
    peer: bool,
    default_paper: bool,
    cloud: bool,
    custom: bool,
) -> bool {
    (!pattern || colors) && (!peer || (!default_paper && (cloud || custom)))
}

#[no_mangle]
pub unsafe extern "C" fn tdesktop_wallpaper_gallery_order(
    papers: *const GalleryPaper,
    count: usize,
    output: *mut usize,
    reset: u64,
    current: u64,
    dark: bool,
) {
    if count == 0 {
        return;
    }
    let papers = unsafe { slice::from_raw_parts(papers, count) };
    let output = unsafe { slice::from_raw_parts_mut(output, count) };
    for (index, slot) in output.iter_mut().enumerate() {
        *slot = index;
    }
    output.sort_by_key(|&index| {
        let paper = &papers[index];
        Reverse((
            reset != 0 && reset == paper.id,
            current == paper.id,
            dark == paper.dark,
            paper.default_paper,
            !paper.default_flag && !paper.legacy1,
            paper.legacy3,
            paper.legacy2,
            paper.legacy1,
        ))
    });
}

#[no_mangle]
pub extern "C" fn tdesktop_wallpaper_gallery_current(
    custom: bool,
    custom_id: u64,
    reset: u64,
    background: u64,
) -> u64 {
    if custom {
        custom_id
    } else if reset != 0 {
        reset
    } else {
        background
    }
}

#[no_mangle]
pub unsafe extern "C" fn tdesktop_wallpaper_gallery_insertion(
    ids: *const u64,
    count: usize,
    id: u64,
    keep_existing: bool,
) -> usize {
    if count == 0 {
        return 0;
    }
    let ids = unsafe { slice::from_raw_parts(ids, count) };
    match ids.iter().position(|&candidate| candidate == id) {
        Some(_) if keep_existing => count + 1,
        Some(index) => index,
        None => count,
    }
}

#[no_mangle]
pub extern "C" fn tdesktop_wallpaper_gallery_reset_uses_theme(
    peer_channel: bool,
    has_token: bool,
) -> bool {
    !peer_channel && has_token
}

#[no_mangle]
pub extern "C" fn tdesktop_wallpaper_gallery_channel_uses_background(
    has_current: bool,
    has_emoji: bool,
) -> bool {
    !has_current || has_emoji
}

#[no_mangle]
pub extern "C" fn tdesktop_wallpaper_gallery_height(
    count: usize,
    height: i32,
    padding: i32,
) -> i32 {
    let rows = count.div_ceil(COLUMNS);
    rows as i32 * (height + padding) + padding
}

#[no_mangle]
pub extern "C" fn tdesktop_wallpaper_gallery_preload(count: usize) -> usize {
    count.min(COLUMNS * 3)
}

#[no_mangle]
pub extern "C" fn tdesktop_wallpaper_gallery_needs_media(local: bool, media: bool) -> bool {
    !local && !media
}

#[no_mangle]
pub extern "C" fn tdesktop_wallpaper_gallery_cell(
    index: usize,
    width: i32,
    height: i32,
    padding: i32,
) -> GalleryCell {
    let row = (index / COLUMNS) as i32;
    let column = (index % COLUMNS) as i32;
    GalleryCell {
        x: padding + column * (width + padding),
        y: padding + row * (height + padding),
    }
}

#[no_mangle]
pub extern "C" fn tdesktop_wallpaper_gallery_paint_range(
    count: usize,
    top: i32,
    height: i32,
    stride: i32,
) -> GalleryRange {
    let stride = i64::from(stride);
    let top = i64::from(top);
    let bottom = top + i64::from(height);
    let first = (top.max(0) / stride) as usize * COLUMNS;
    let end = ((bottom.max(0) + stride - 1) / stride) as usize * COLUMNS;
    GalleryRange {
        first: first.min(count),
        end: end.min(count),
    }
}

#[no_mangle]
pub extern "C" fn tdesktop_wallpaper_gallery_release_media(
    top: i32,
    height: i32,
    visible_top: i32,
    visible_bottom: i32,
) -> bool {
    top + height <= visible_top || top >= visible_bottom
}

#[no_mangle]
pub extern "C" fn tdesktop_wallpaper_gallery_hit(
    count: usize,
    x: i32,
    y: i32,
    width: i32,
    height: i32,
    padding: i32,
) -> i32 {
    let row = (y - padding) / (height + padding);
    let column = (x - padding) / (width + padding);
    let index = row * COLUMNS as i32 + column;
    if y - row * (height + padding) > padding + height
        || x - column * (width + padding) > padding + width
        || index as usize >= count
    {
        -1
    } else {
        index
    }
}

#[no_mangle]
pub extern "C" fn tdesktop_wallpaper_gallery_can_delete(
    channel: bool,
    cloud: bool,
    default_paper: bool,
    legacy2: bool,
    legacy3: bool,
    current: bool,
) -> bool {
    !channel && cloud && !default_paper && !legacy2 && !legacy3 && !current
}

#[no_mangle]
pub extern "C" fn tdesktop_wallpaper_gallery_same_id(paper: u64, reset: u64) -> bool {
    paper == reset
}

#[no_mangle]
pub extern "C" fn tdesktop_wallpaper_gallery_delete_area(
    x: i32,
    y: i32,
    width: i32,
    height: i32,
    padding: i32,
    icon_width: i32,
    icon_height: i32,
) -> bool {
    let row = (y - padding) / (height + padding);
    let column = (x - padding) / (width + padding);
    let left = (column + 1) * (width + padding) - icon_width;
    let bottom = row * (height + padding) + padding + icon_height;
    x >= left && y < bottom
}

#[repr(C)]
pub struct GalleryCrop {
    x: i32,
    y: i32,
    width: i32,
    height: i32,
}

#[no_mangle]
pub extern "C" fn tdesktop_wallpaper_gallery_crop(
    from_width: i32,
    from_height: i32,
    target_width: i32,
    target_height: i32,
) -> GalleryCrop {
    let across = i64::from(from_width) * i64::from(target_height);
    let down = i64::from(from_height) * i64::from(target_width);
    let (width, height) = if across > down {
        ((down / i64::from(target_height)) as i32, from_height)
    } else {
        (from_width, (across / i64::from(target_width)) as i32)
    };
    GalleryCrop {
        x: (from_width - width) / 2,
        y: (from_height - height) / 2,
        width,
        height,
    }
}
