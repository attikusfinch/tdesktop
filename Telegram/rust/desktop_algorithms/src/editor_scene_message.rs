/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/

#[repr(C)]
#[derive(Clone, Copy)]
pub struct Size {
    width: i32,
    height: i32,
}

impl Size {
    fn is_empty(self) -> bool {
        self.width <= 0 || self.height <= 0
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
pub struct LoadingGeometry {
    x: f64,
    y: f64,
    side: f64,
    line: f64,
}

#[repr(u8)]
pub enum VideoAction {
    Ignore,
    Clear,
    TryClip,
    Keep,
}

#[repr(u8)]
pub enum RadialAction {
    Clear,
    Start,
    Update,
}

#[repr(u8)]
pub enum Content {
    Image,
    Composite,
    Frame,
}

#[no_mangle]
pub extern "C" fn tdesktop_editor_message_ratio(width: f64, logical_width: i32) -> i32 {
    ((width / f64::from(logical_width)).ceil() as i32).clamp(1, 8)
}

#[no_mangle]
pub extern "C" fn tdesktop_editor_message_aspect(size: Size) -> f64 {
    f64::from(size.height) / f64::from(size.width)
}

#[no_mangle]
pub extern "C" fn tdesktop_editor_message_ratio_upgrade(requested: i32, current: i32) -> bool {
    requested > current
}

#[no_mangle]
pub extern "C" fn tdesktop_editor_message_hole(media: Rect, ratio: i32) -> Rect {
    Rect {
        x: media.x.saturating_mul(ratio),
        y: media.y.saturating_mul(ratio),
        width: media.width.saturating_mul(ratio),
        height: media.height.saturating_mul(ratio),
    }
}

#[no_mangle]
pub extern "C" fn tdesktop_editor_message_cover(hole: Rect, video: Size) -> Rect {
    if video.is_empty() || hole.width <= 0 || hole.height <= 0 {
        return hole;
    }
    let scale = (f64::from(hole.width) / f64::from(video.width))
        .max(f64::from(hole.height) / f64::from(video.height));
    let width = (f64::from(video.width) * scale).ceil() as i32;
    let height = (f64::from(video.height) * scale).ceil() as i32;
    Rect {
        x: hole.x.saturating_add(hole.width / 2 - width / 2),
        y: hole.y.saturating_add(hole.height / 2 - height / 2),
        width,
        height,
    }
}

#[no_mangle]
pub extern "C" fn tdesktop_editor_message_playback_size(frames: Size, dpr: f64) -> Size {
    let side = frames.width.max(frames.height);
    let fit = (1024. / f64::from(side)).min(1.);
    Size {
        width: ((f64::from(frames.width) * fit / dpr).round() as i32).max(1),
        height: ((f64::from(frames.height) * fit / dpr).round() as i32).max(1),
    }
}

#[no_mangle]
pub extern "C" fn tdesktop_editor_message_loading_geometry(
    x: f64,
    y: f64,
    width: f64,
    logical_width: i32,
    media: Rect,
    thumb_side: f64,
    radial_line: f64,
) -> LoadingGeometry {
    let scale = width / f64::from(logical_width);
    let center_x = x + (f64::from(media.x) + f64::from(media.width) / 2.) * scale;
    let center_y = y + (f64::from(media.y) + f64::from(media.height) / 2.) * scale;
    let side = thumb_side * scale;
    let line = radial_line * scale;
    LoadingGeometry {
        x: center_x - side / 2. + line,
        y: center_y - side / 2. + line,
        side: side - 2. * line,
        line,
    }
}

#[no_mangle]
pub extern "C" fn tdesktop_editor_message_video_action(
    video: bool,
    normal: bool,
    clip: bool,
) -> VideoAction {
    if !video {
        VideoAction::Ignore
    } else if !normal {
        VideoAction::Clear
    } else if !clip {
        VideoAction::TryClip
    } else {
        VideoAction::Keep
    }
}

#[no_mangle]
pub extern "C" fn tdesktop_editor_message_radial(loading: bool, radial: bool) -> RadialAction {
    if !loading {
        RadialAction::Clear
    } else if radial {
        RadialAction::Update
    } else {
        RadialAction::Start
    }
}

#[no_mangle]
pub extern "C" fn tdesktop_editor_message_content(
    cutout: bool,
    widget: bool,
    composite: bool,
) -> Content {
    if cutout && widget {
        Content::Frame
    } else if cutout && composite {
        Content::Composite
    } else {
        Content::Image
    }
}

#[no_mangle]
pub extern "C" fn tdesktop_editor_message_export_cutout(cutout: bool, image: bool) -> bool {
    cutout && image
}
