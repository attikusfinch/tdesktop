/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#[repr(C)]
#[derive(Clone, Copy, Default)]
pub struct Size {
    width: i32,
    height: i32,
}

#[repr(C)]
#[derive(Clone, Copy, Default)]
pub struct Rect {
    x: i32,
    y: i32,
    width: i32,
    height: i32,
}

impl Rect {
    fn is_empty(self) -> bool {
        self.width <= 0 || self.height <= 0
    }
}

#[repr(C)]
struct MaskCorner {
    line_x: f64,
    line_y: f64,
    arc_x: f64,
    arc_y: f64,
    diameter: f64,
    angle: f64,
}

#[repr(C)]
pub struct MaskPath {
    start_x: f64,
    start_y: f64,
    corners: [MaskCorner; 4],
}

#[repr(u8)]
pub enum Render {
    Empty,
    TryBase,
    Full,
}

#[no_mangle]
pub extern "C" fn tdesktop_editor_message_render_layout(dirty: bool, element: bool) -> bool {
    dirty && element
}

#[no_mangle]
pub extern "C" fn tdesktop_editor_message_render_width(
    left: i32,
    maximum: i32,
    right: i32,
    photo_skip: i32,
) -> i32 {
    left + maximum + right + photo_skip
}

#[no_mangle]
pub extern "C" fn tdesktop_editor_message_render_bounds(opaque: Rect, image: Size) -> Rect {
    // Even a null opaque rectangle is padded before clipping to the image.
    let x = (opaque.x - 1).max(0);
    let y = (opaque.y - 1).max(0);
    let right = (opaque.x + opaque.width + 1).min(image.width);
    let bottom = (opaque.y + opaque.height + 1).min(image.height);
    if right <= x || bottom <= y {
        Rect::default()
    } else {
        Rect {
            x,
            y,
            width: right - x,
            height: bottom - y,
        }
    }
}

#[no_mangle]
pub extern "C" fn tdesktop_editor_message_render_has_bounds(bounds: Rect) -> bool {
    !bounds.is_empty()
}

#[no_mangle]
pub extern "C" fn tdesktop_editor_message_render_project(
    media: Rect,
    origin_x: i32,
    origin_y: i32,
) -> Rect {
    Rect {
        x: media.x + origin_x,
        y: media.y + origin_y,
        ..media
    }
}

#[no_mangle]
pub extern "C" fn tdesktop_editor_message_render_mask(video: bool, media: Rect) -> Size {
    if !video || media.is_empty() {
        Size::default()
    } else {
        Size {
            width: media.width,
            height: media.height,
        }
    }
}

#[no_mangle]
pub extern "C" fn tdesktop_editor_message_render_mask_path(
    size: Size,
    top_left: f64,
    top_right: f64,
    bottom_left: f64,
    bottom_right: f64,
) -> MaskPath {
    let right = f64::from(size.width);
    let bottom = f64::from(size.height);
    let corner = |line_x, line_y, arc_x, arc_y, radius, angle| MaskCorner {
        line_x,
        line_y,
        arc_x,
        arc_y,
        diameter: 2. * radius,
        angle,
    };
    MaskPath {
        start_x: top_left,
        start_y: 0.,
        corners: [
            corner(
                right - top_right,
                0.,
                right - 2. * top_right,
                0.,
                top_right,
                90.,
            ),
            corner(
                right,
                bottom - bottom_right,
                right - 2. * bottom_right,
                bottom - 2. * bottom_right,
                bottom_right,
                0.,
            ),
            corner(
                bottom_left,
                bottom,
                0.,
                bottom - 2. * bottom_left,
                bottom_left,
                270.,
            ),
            corner(0., top_left, 0., 0., top_left, 180.),
        ],
    }
}

#[no_mangle]
pub extern "C" fn tdesktop_editor_message_render_action(
    element: bool,
    bounds: Rect,
    ratio: i32,
) -> Render {
    if !element || bounds.is_empty() {
        Render::Empty
    } else if ratio == 1 {
        Render::TryBase
    } else {
        Render::Full
    }
}

#[no_mangle]
pub extern "C" fn tdesktop_editor_message_render_userpic_top(
    height: i32,
    bottom_margin: i32,
    size: i32,
) -> i32 {
    height - bottom_margin - size
}
