/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
use crate::editor_zoom;

const MIN_ZOOM: f64 = 1.0;
const GEOMETRY_EPSILON: f64 = 0.0001;

#[repr(C)]
pub struct Point {
    x: f64,
    y: f64,
}

#[repr(i32)]
pub enum Pan {
    Disabled,
    Items,
    Canvas,
}

#[no_mangle]
pub extern "C" fn tdesktop_editor_paint_canvas_outer_geometry(zoom: f64) -> bool {
    zoom - MIN_ZOOM > GEOMETRY_EPSILON
}

#[no_mangle]
pub extern "C" fn tdesktop_editor_paint_canvas_recenter(
    fit_zoom: f64,
    viewport_empty: bool,
    zoom: f64,
) -> bool {
    fit_zoom <= 0.0 || viewport_empty || zoom == MIN_ZOOM
}

#[no_mangle]
pub extern "C" fn tdesktop_editor_paint_canvas_pan(fixed_crop: bool, zoom: f64) -> Pan {
    if fixed_crop {
        Pan::Items
    } else if zoom > MIN_ZOOM {
        Pan::Canvas
    } else {
        Pan::Disabled
    }
}

#[no_mangle]
pub extern "C" fn tdesktop_editor_paint_canvas_target(
    shown: f64,
    target: f64,
    animating: bool,
    factor: f64,
    at_limit: bool,
) -> editor_zoom::CanvasChange {
    editor_zoom::tdesktop_editor_zoom_canvas(
        if animating { target } else { shown },
        factor,
        at_limit,
    )
}

#[no_mangle]
pub extern "C" fn tdesktop_editor_paint_canvas_scale(
    ratio_w: f64,
    ratio_h: f64,
    zoom: f64,
) -> Point {
    Point {
        x: ratio_w * zoom,
        y: ratio_h * zoom,
    }
}

#[no_mangle]
pub extern "C" fn tdesktop_editor_paint_canvas_anchor_center(
    center: Point,
    scene_at_focus: Point,
    anchor: Point,
) -> Point {
    Point {
        x: center.x - (scene_at_focus.x - anchor.x),
        y: center.y - (scene_at_focus.y - anchor.y),
    }
}

#[no_mangle]
pub extern "C" fn tdesktop_editor_paint_canvas_anchor_residual(
    focus: Point,
    landed: Point,
) -> Point {
    Point {
        x: (focus.x - landed.x).clamp(-1.0, 1.0),
        y: (focus.y - landed.y).clamp(-1.0, 1.0),
    }
}

#[no_mangle]
pub extern "C" fn tdesktop_editor_paint_canvas_message_width(
    scene: Point,
    bubble: Point,
    reference_width: f64,
) -> f64 {
    let scale = scene.x / reference_width;
    let width = bubble.x * scale;
    let height = bubble.y * scale;
    let fit = 1.0_f64
        .min(scene.x * 0.88 / width)
        .min(scene.y * 0.7 / height);
    (width * fit).ceil()
}

#[no_mangle]
pub extern "C" fn tdesktop_editor_paint_canvas_media_width(scene: Point, media: Point) -> f64 {
    let aspect = media.x / media.y;
    let width = if aspect > 1.0 {
        (scene.x * 0.5).floor()
    } else {
        (scene.y * 0.5).floor() * aspect
    };
    width.min(scene.x).min(scene.y * aspect)
}
