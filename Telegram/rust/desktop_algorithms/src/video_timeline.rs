/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/

const MAX_FRAMES: i32 = 24;
const MAX_CACHED_SETS: usize = 8;
const SEEK_THROTTLE: i64 = 120;

#[repr(C)]
pub struct FrameStrip {
    count: i32,
    width: i32,
}

#[repr(C)]
pub struct FrameSet {
    from: i64,
    span: i64,
    count: i32,
    width: i32,
    height: i32,
}

#[repr(C)]
pub struct FrameTile {
    width: i32,
    source_left: i32,
}

fn ceil_div(width: i32, step: i32) -> i32 {
    (width - 1) / step + 1
}

#[no_mangle]
pub extern "C" fn tdesktop_video_timeline_strip(
    width: i32,
    height: i32,
    media_width: i32,
    media_height: i32,
) -> FrameStrip {
    if width <= 0 || height <= 0 || media_width <= 0 || media_height <= 0 {
        return FrameStrip { count: 0, width: 0 };
    }
    let aspect_width = (f64::from(height * media_width) / f64::from(media_height)).round() as i32;
    let count = ceil_div(width, aspect_width.max(1)).min(MAX_FRAMES);
    FrameStrip {
        count,
        width: ceil_div(width, count),
    }
}

#[no_mangle]
pub extern "C" fn tdesktop_video_timeline_preview_width(width: i32, scaled_width: i32) -> i32 {
    scaled_width.max((width + MAX_FRAMES - 1) / MAX_FRAMES)
}

#[no_mangle]
pub extern "C" fn tdesktop_video_timeline_cache_over_limit(size: usize) -> bool {
    size > MAX_CACHED_SETS
}

#[no_mangle]
pub extern "C" fn tdesktop_video_timeline_matches(wanted: FrameSet, candidate: FrameSet) -> bool {
    wanted.count == candidate.count
        && wanted.from == candidate.from
        && wanted.span == candidate.span
        && wanted.height == candidate.height
        && f64::from((wanted.width - candidate.width).abs()) <= f64::from(candidate.width) * 0.25
}

#[no_mangle]
pub extern "C" fn tdesktop_video_timeline_sample(set: FrameSet, index: i32) -> i64 {
    set.from + ((f64::from(index) + 0.5) * set.span as f64 / f64::from(set.count)).round() as i64
}

#[no_mangle]
pub extern "C" fn tdesktop_video_timeline_boundary(set: FrameSet, index: i32) -> i64 {
    set.from + i64::from(index) * set.span / i64::from(set.count)
}

#[no_mangle]
pub extern "C" fn tdesktop_video_timeline_slot(
    left: i32,
    right: i32,
    strip_left: i32,
    strip_right: i32,
) -> i32 {
    if right <= strip_left || left >= strip_right {
        0
    } else {
        (right - left).max(1)
    }
}

#[no_mangle]
pub extern "C" fn tdesktop_video_timeline_tile(slot: i32, natural: i32) -> FrameTile {
    FrameTile {
        width: slot.min(natural),
        source_left: ((natural - slot) / 2).max(0),
    }
}

#[no_mangle]
pub extern "C" fn tdesktop_video_timeline_cover_y(
    strip_y: i32,
    overflow: i32,
    outline: i32,
    skip: i32,
    active_size: i32,
) -> i32 {
    strip_y - overflow - outline - skip - active_size / 2
}

#[no_mangle]
pub extern "C" fn tdesktop_video_timeline_cover_visible(
    x: i32,
    strip_left: i32,
    strip_right: i32,
) -> bool {
    x >= strip_left && x <= strip_right
}

#[no_mangle]
pub extern "C" fn tdesktop_video_timeline_seek_delay(timer_active: bool) -> i64 {
    if timer_active {
        0
    } else {
        SEEK_THROTTLE
    }
}

#[no_mangle]
pub extern "C" fn tdesktop_video_timeline_resume(latest: i64, from: i64, till: i64) -> i64 {
    if latest >= till {
        from
    } else {
        latest.max(from)
    }
}
