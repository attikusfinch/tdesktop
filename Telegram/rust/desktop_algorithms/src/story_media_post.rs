/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#[repr(C)]
pub struct VideoRect {
    x: f64,
    y: f64,
    width: f64,
    height: f64,
}

#[repr(C)]
pub struct AnimatedExport {
    max_duration: i64,
    max_side: i32,
    enabled: bool,
    silent_loop: bool,
}

#[repr(i32)]
pub enum Background {
    Keep,
    Photo,
    Thumbnail,
}

#[no_mangle]
pub extern "C" fn tdesktop_story_background(valid: bool, video: bool) -> Background {
    if valid {
        Background::Keep
    } else if video {
        Background::Thumbnail
    } else {
        Background::Photo
    }
}

#[no_mangle]
pub extern "C" fn tdesktop_story_transform(angle: i32, flipped: bool) -> bool {
    angle != 0 || flipped
}

#[no_mangle]
pub extern "C" fn tdesktop_story_video_rect(
    x: f64,
    y: f64,
    width: f64,
    aspect_ratio: f64,
) -> VideoRect {
    let height = width * aspect_ratio;
    VideoRect {
        x: x - width / 2.0,
        y: y - height / 2.0,
        width,
        height,
    }
}

#[no_mangle]
pub extern "C" fn tdesktop_story_output_side(
    photo_width: i32,
    photo_height: i32,
    thumbnail_width: i32,
    thumbnail_height: i32,
    video_based: bool,
    full_side: i32,
    reduced_side: i32,
) -> i32 {
    let photo_side = if video_based {
        0
    } else {
        photo_width.max(photo_height)
    };
    if photo_side.max(thumbnail_width).max(thumbnail_height) >= full_side {
        full_side
    } else {
        reduced_side
    }
}

#[no_mangle]
pub extern "C" fn tdesktop_story_passthrough_size(
    width: i32,
    height: i32,
    photo_width: i32,
    photo_height: i32,
    video_width: i32,
    video_height: i32,
) -> bool {
    (width == photo_width && height == photo_height)
        || (width == video_width && height == video_height)
}

#[no_mangle]
pub extern "C" fn tdesktop_story_placement_fits(
    width_delta: f64,
    height_delta: f64,
    x_delta: f64,
    y_delta: f64,
) -> bool {
    width_delta.abs() < 0.001
        && height_delta.abs() < 0.001
        && x_delta.abs() < 0.001
        && y_delta.abs() < 0.001
}

#[no_mangle]
pub extern "C" fn tdesktop_story_video_edits_allow_copy(
    flipped: bool,
    volume: f64,
    from: i64,
    till: i64,
    duration: i64,
    rotation: f64,
    scale: f64,
) -> bool {
    // Keep the original rejection comparisons, including unordered floats.
    !(flipped
        || (volume - 1.0).abs() > 0.01
        || from > 0
        || (till > 0 && duration > 0 && till < duration)
        || rotation.abs() > 0.01
        || (scale - 1.0).abs() > 0.001)
}

#[no_mangle]
pub extern "C" fn tdesktop_story_video_probe_allows_copy(
    empty: bool,
    h264: bool,
    yuv420: bool,
    rotation: i32,
    has_audio: bool,
    audio_remuxable: bool,
    duration: i64,
    max_duration: i64,
    file_size: i64,
    max_file_size: i64,
) -> bool {
    !empty
        && h264
        && yuv420
        && rotation == 0
        && (!has_audio || audio_remuxable)
        && duration > 0
        && duration <= max_duration
        && file_size <= max_file_size
}

#[no_mangle]
pub extern "C" fn tdesktop_story_canvas_touched(
    angle: i32,
    flipped: bool,
    cropped: bool,
    positioned: bool,
) -> bool {
    tdesktop_story_transform(angle, flipped) || cropped || positioned
}

#[no_mangle]
pub extern "C" fn tdesktop_story_animated_export(
    has_video: bool,
    has_animated_or_sound: bool,
    max_side: i32,
    max_duration: i64,
) -> AnimatedExport {
    AnimatedExport {
        max_duration,
        max_side,
        enabled: has_video || has_animated_or_sound,
        silent_loop: false,
    }
}

#[no_mangle]
pub extern "C" fn tdesktop_story_initial_trim(duration: i64, max_duration: i64) -> i64 {
    if duration > max_duration {
        max_duration
    } else {
        0
    }
}
