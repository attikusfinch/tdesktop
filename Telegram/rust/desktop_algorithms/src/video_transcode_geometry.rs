/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#[repr(C)]
#[derive(Clone, Copy, PartialEq, Eq)]
pub struct Size {
    width: i32,
    height: i32,
}

impl Size {
    fn empty(self) -> bool {
        self.width <= 0 || self.height <= 0
    }

    fn even(self) -> Self {
        Self {
            width: (self.width & !1).max(2),
            height: (self.height & !1).max(2),
        }
    }
}

#[repr(C)]
pub struct Rect {
    x: i32,
    y: i32,
    width: i32,
    height: i32,
}

#[repr(C)]
pub struct DisplayPlan {
    target: Size,
    rotation: i32,
    bake: bool,
}

#[no_mangle]
pub extern "C" fn tg_video_transcode_normalize_angle(angle: i32) -> i32 {
    let angle = angle.rem_euclid(360);
    if angle % 90 == 0 {
        angle
    } else {
        0
    }
}

#[no_mangle]
pub extern "C" fn tg_video_transcode_even_size(size: Size) -> Size {
    size.even()
}

pub type Round = extern "C" fn(f64) -> f64;

#[no_mangle]
pub extern "C" fn tg_video_transcode_downscaled_size(
    size: Size,
    target: i32,
    round: Round,
) -> Size {
    let shorter = size.width.min(size.height);
    if target <= 0 || shorter <= target {
        return Size {
            width: -1,
            height: -1,
        };
    }
    let scale = f64::from(target) / f64::from(shorter);
    Size {
        width: round(f64::from(size.width) * scale) as i32,
        height: round(f64::from(size.height) * scale) as i32,
    }
    .even()
}

#[no_mangle]
pub extern "C" fn tg_video_transcode_display_plan(
    display: Size,
    crop: Size,
    exact: Size,
    shorter: i32,
    angle: i32,
    cropped: bool,
    flipped: bool,
    has_cover: bool,
    has_canvas: bool,
    round: Round,
) -> DisplayPlan {
    let rotation = tg_video_transcode_normalize_angle(angle);
    let bake = cropped || rotation != 0 || flipped || !exact.empty() || has_cover || has_canvas;
    let oriented = if !bake {
        display
    } else if matches!(rotation, 90 | 270) {
        Size {
            width: crop.height,
            height: crop.width,
        }
    } else {
        crop
    };
    let target = if !exact.empty() {
        exact.even()
    } else {
        let downscaled = tg_video_transcode_downscaled_size(oriented, shorter, round);
        if downscaled.empty() {
            oriented.even()
        } else {
            downscaled
        }
    };
    DisplayPlan {
        target,
        rotation,
        bake,
    }
}

#[no_mangle]
pub extern "C" fn tg_video_transcode_coded_crop(crop: Rect, rotation: i32, coded: Size) -> Rect {
    match rotation {
        90 => Rect {
            x: crop.y,
            y: coded.height - crop.x - crop.width,
            width: crop.height,
            height: crop.width,
        },
        180 => Rect {
            x: coded.width - crop.x - crop.width,
            y: coded.height - crop.y - crop.height,
            ..crop
        },
        270 => Rect {
            x: coded.width - crop.y - crop.height,
            y: crop.x,
            width: crop.height,
            height: crop.width,
        },
        _ => crop,
    }
}

#[no_mangle]
pub extern "C" fn tg_video_transcode_duration(from: i64, till: i64, duration: i64) -> i64 {
    // Source durations are nonnegative. Treat an invalid duration as empty.
    if duration <= 0 {
        return 0;
    }
    let from = from.clamp(0, duration);
    let till = if till > from {
        till.min(duration)
    } else {
        duration
    };
    till - from
}

fn sanitized_fps(fps: f64) -> f64 {
    if fps > 1.0 && fps < 121.0 {
        fps
    } else {
        30.0
    }
}

fn target_bitrate(size: Size, fps: f64) -> i32 {
    let pixels = i64::from(size.width) * i64::from(size.height);
    (pixels as f64 * sanitized_fps(fps) * 0.07).clamp(600_000.0, 6_800_000.0) as i32
}

#[no_mangle]
pub extern "C" fn tg_video_transcode_target_bitrate(size: Size, fps: f64) -> i32 {
    target_bitrate(size, fps)
}

#[no_mangle]
pub extern "C" fn tg_video_transcode_sanitized_fps(fps: f64) -> f64 {
    sanitized_fps(fps)
}

fn limiting_fps(fps: f64, limit: f64) -> bool {
    limit > 0.0 && fps > limit * 1.05
}

#[repr(C)]
pub struct SkipInfo {
    display: Size,
    exact: Size,
    duration: i64,
    till: i64,
    video_bitrate: i64,
    fps: f64,
    fps_limit: f64,
    rotation: i32,
    target_shorter: i32,
    valid_codec: bool,
    nonfull_crop: bool,
    audio_changed: bool,
}

#[no_mangle]
pub extern "C" fn tg_video_transcode_can_skip(info: SkipInfo) -> bool {
    info.valid_codec
        && info.rotation == 0
        && info.display == info.display.even()
        && info.duration > 0
        && info.video_bitrate > 0
        && !info.nonfull_crop
        && !(info.till > 0
            && info
                .till
                .saturating_add((500.0 / sanitized_fps(info.fps)) as i64)
                < info.duration)
        && !info.audio_changed
        && !limiting_fps(info.fps, info.fps_limit)
        && (info.exact.empty() || info.display == info.exact)
        && (info.target_shorter <= 0
            || info.display.width.min(info.display.height) <= info.target_shorter)
        && info.video_bitrate <= i64::from(target_bitrate(info.display, info.fps))
}

#[repr(C)]
pub struct Estimate {
    target: Size,
    coded: Size,
    from: i64,
    till: i64,
    duration: i64,
    file_size: i64,
    video_bitrate: i64,
    audio_bitrate: i64,
    fps: f64,
    fps_limit: f64,
    audio_channels: i32,
    audio_frequency: i32,
    audio_bitrate_per_channel: i32,
    bake: bool,
    video_remuxable: bool,
    audio_remuxable: bool,
    has_audio: bool,
    remove_audio: bool,
    silent_audio: bool,
}

#[no_mangle]
pub extern "C" fn tg_video_transcode_estimate(info: Estimate, round: Round) -> i64 {
    let limiting = limiting_fps(info.fps, info.fps_limit);
    let fps = sanitized_fps(if limiting { info.fps_limit } else { info.fps });
    let trimmed =
        info.from > 0 || (info.till > 0 && (info.duration == 0 || info.till < info.duration));
    let span = tg_video_transcode_duration(info.from, info.till, info.duration);
    if span <= 0 {
        return 0;
    }
    let seconds = span as f64 / 1000.0;
    let copy_video =
        !info.bake && !trimmed && !limiting && info.target == info.coded && info.video_remuxable;
    // With an unknown video bitrate, use the original file size for remuxing.
    if copy_video && info.video_bitrate <= 0 {
        return info.file_size;
    }
    let video_bitrate = if copy_video {
        info.video_bitrate as f64
    } else {
        let wanted = i64::from(target_bitrate(info.target, fps));
        let bitrate = if info.video_bitrate > 0 {
            wanted.min(info.video_bitrate)
        } else {
            wanted
        };
        // OpenH264 overshoots its bitrate above its 60 fps rate-control limit.
        bitrate as f64 * (60.0 / fps).min(1.0)
    };
    let silent = !info.remove_audio && !info.has_audio && info.silent_audio;
    let audio_bitrate = if info.remove_audio || !info.has_audio {
        if silent {
            7_000.0
        } else {
            0.0
        }
    } else if info.audio_remuxable && info.audio_bitrate > 0 {
        info.audio_bitrate as f64
    } else {
        f64::from(info.audio_bitrate_per_channel * info.audio_channels.clamp(1, 2))
    };
    // Measured MP4 overhead includes fixed boxes and per-sample tables.
    let container = 2_000.0
        + 12.0 * seconds * fps
        + if audio_bitrate > 0.0 && !silent {
            10.0 * seconds * f64::from(info.audio_frequency) / 1_024.0
        } else {
            0.0
        };
    let bytes = (video_bitrate + audio_bitrate) * seconds / 8.0 + container;
    (round(bytes) as i64).max(1)
}
