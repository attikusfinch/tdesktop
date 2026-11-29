/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/

use std::f64::consts::{FRAC_PI_2, PI};

const STAR_WIDTH: f64 = 1.902113;
const STAR_HEIGHT: f64 = 1.809017;
const MAX_BEND_RATIO: f64 = 0.35;

#[repr(C)]
#[derive(Clone, Copy)]
pub struct Point {
    x: f64,
    y: f64,
}

#[repr(C)]
pub struct Arrow {
    start: Point,
    control: Point,
    end: Point,
    head_side: f64,
}

#[repr(C)]
pub struct Triangle {
    points: [Point; 3],
    valid: bool,
}

#[repr(C)]
pub struct Star {
    points: [Point; 10],
}

#[repr(C)]
pub struct Bubble {
    body_height: f64,
    rounding: f64,
    tail: Triangle,
}

fn min(a: f64, b: f64) -> f64 {
    if b < a {
        b
    } else {
        a
    }
}

fn max(a: f64, b: f64) -> f64 {
    if a < b {
        b
    } else {
        a
    }
}

fn head_side(width: f64, stroke: f64) -> f64 {
    if width <= 0.0 {
        return 0.0;
    }
    min(max(max(0.16 * width, 2.5 * stroke), 0.0), width / 3.0)
}

#[no_mangle]
pub extern "C" fn tdesktop_editor_shape_star_aspect() -> f64 {
    STAR_HEIGHT / STAR_WIDTH
}

#[no_mangle]
pub extern "C" fn tdesktop_editor_shape_size(width: f64, height: f64, stroke: f64) -> Point {
    Point {
        x: max(width - stroke, 1.0),
        y: max(height - stroke, 1.0),
    }
}

#[no_mangle]
pub extern "C" fn tdesktop_editor_shape_rounding(width: f64, height: f64) -> f64 {
    0.234 * min(width, height) / 2.0
}

#[no_mangle]
pub extern "C" fn tdesktop_editor_shape_star(center: Point, width: f64, height: f64) -> Star {
    let outer = min(width / STAR_WIDTH, height / STAR_HEIGHT);
    let inner = outer * 0.4316;
    let center_y = center.y - (STAR_HEIGHT * outer / 2.0 - outer);
    Star {
        points: std::array::from_fn(|i| {
            let angle = -FRAC_PI_2 + (i / 2) as f64 * 2.0 * PI / 5.0;
            let (radius, angle) = if i % 2 == 0 {
                (outer, angle)
            } else {
                (inner, angle + PI / 5.0)
            };
            Point {
                x: center.x + radius * angle.cos(),
                y: center_y + radius * angle.sin(),
            }
        }),
    }
}

#[no_mangle]
pub extern "C" fn tdesktop_editor_shape_bubble(
    origin: Point,
    width: f64,
    height: f64,
    direction: f64,
) -> Bubble {
    let body_height = height * (2.0 / 2.25);
    let center = Point {
        x: origin.x + width / 2.0,
        y: origin.y + body_height / 2.0,
    };
    let tip = Point {
        x: center.x + direction * 0.75 * width / 2.0,
        y: origin.y + height,
    };
    let dx = tip.x - center.x;
    let dy = tip.y - center.y;
    let length = dx.hypot(dy);
    let mut tail = Triangle {
        points: [tip; 3],
        valid: length > 0.0,
    };
    if tail.valid {
        let half_base = min(width, body_height) / 4.0;
        let x = (-dy / length) * half_base;
        let y = (dx / length) * half_base;
        tail.points[0] = Point {
            x: center.x + x,
            y: center.y + y,
        };
        tail.points[2] = Point {
            x: center.x - x,
            y: center.y - y,
        };
    }
    Bubble {
        body_height,
        rounding: tdesktop_editor_shape_rounding(width, body_height),
        tail,
    }
}

#[repr(u8)]
pub enum DragAction {
    Wait,
    Bend,
    Stretch,
    Delegate,
}

#[no_mangle]
pub extern "C" fn tdesktop_editor_shape_direction(flipped: bool) -> f64 {
    if flipped {
        -1.0
    } else {
        1.0
    }
}

#[no_mangle]
pub extern "C" fn tdesktop_editor_shape_clamp_bend(bend: f64) -> f64 {
    bend.clamp(-1.0, 1.0)
}

#[no_mangle]
pub extern "C" fn tdesktop_editor_shape_frame_height(
    arrow: bool,
    height: f64,
    current_height: f64,
) -> f64 {
    if arrow {
        current_height
    } else {
        height
    }
}

#[no_mangle]
pub extern "C" fn tdesktop_editor_shape_below_minimum(draft: bool, fits: bool) -> bool {
    draft && !fits
}

#[no_mangle]
pub extern "C" fn tdesktop_editor_shape_frame_aspect(
    width: f64,
    height: f64,
    aspect: &mut f64,
) -> bool {
    if width > 0.0 {
        *aspect = height / width;
        true
    } else {
        false
    }
}

#[no_mangle]
pub extern "C" fn tdesktop_editor_shape_arrow_aspect(
    arrow: bool,
    width: f64,
    stroke: f64,
    bend: f64,
    aspect: &mut f64,
) -> bool {
    if !arrow || width <= 0.0 {
        return false;
    }
    let middle = bend.abs() * MAX_BEND_RATIO * width;
    let padding = head_side(width, stroke) * 0.75 + stroke;
    *aspect = 2.0 * (middle + padding) / width;
    true
}

#[no_mangle]
pub extern "C" fn tdesktop_editor_shape_arrow_bend(
    width: f64,
    center_y: f64,
    y: f64,
    bend: &mut f64,
) -> bool {
    let limit = MAX_BEND_RATIO * width;
    if limit <= 0.0 {
        return false;
    }
    *bend = (y - center_y) / limit;
    true
}

#[no_mangle]
pub extern "C" fn tdesktop_editor_shape_bend_handle_enabled(arrow: bool, selected: bool) -> bool {
    arrow && selected
}

#[no_mangle]
pub extern "C" fn tdesktop_editor_shape_drag_action(
    threshold_passed: bool,
    bend_dragging: bool,
    handling: bool,
    shift: bool,
    control: bool,
) -> DragAction {
    if !threshold_passed {
        DragAction::Wait
    } else if bend_dragging {
        DragAction::Bend
    } else if handling && !shift && control {
        DragAction::Stretch
    } else {
        DragAction::Delegate
    }
}

#[no_mangle]
pub extern "C" fn tdesktop_editor_shape_drag_size(
    arrow: bool,
    position: Point,
    current_height: f64,
) -> Point {
    Point {
        x: (2.0 * position.x).abs(),
        y: tdesktop_editor_shape_frame_height(arrow, (2.0 * position.y).abs(), current_height),
    }
}

#[no_mangle]
pub extern "C" fn tdesktop_editor_shape_arrow(
    center: Point,
    width: f64,
    stroke: f64,
    bend: f64,
    direction: f64,
) -> Arrow {
    let head_side = head_side(width, stroke);
    let middle = bend * MAX_BEND_RATIO * width;
    Arrow {
        start: Point {
            x: center.x - direction * width / 2.0,
            y: center.y - middle,
        },
        control: Point {
            x: center.x,
            y: center.y + 3.0 * middle,
        },
        end: Point {
            x: center.x + direction * (width / 2.0 - head_side / 2.0),
            y: center.y - middle,
        },
        head_side,
    }
}

#[no_mangle]
pub extern "C" fn tdesktop_editor_shape_arrow_handle(arrow: Arrow) -> Point {
    Point {
        x: (arrow.start.x + arrow.end.x) * 0.25 + arrow.control.x * 0.5,
        y: (arrow.start.y + arrow.end.y) * 0.25 + arrow.control.y * 0.5,
    }
}

#[no_mangle]
pub extern "C" fn tdesktop_editor_shape_arrow_head(arrow: Arrow) -> Triangle {
    let dx = arrow.end.x - arrow.control.x;
    let dy = arrow.end.y - arrow.control.y;
    let length = dx.hypot(dy);
    if length <= 0.0 {
        return Triangle {
            points: [arrow.end; 3],
            valid: false,
        };
    }
    let x = dx / length;
    let y = dy / length;
    let side = arrow.head_side;
    let apex = Point {
        x: arrow.end.x + x * (side / 2.0),
        y: arrow.end.y + y * (side / 2.0),
    };
    let corner = |angle: f64| Point {
        x: apex.x - (x * angle.cos() - y * angle.sin()) * side,
        y: apex.y - (x * angle.sin() + y * angle.cos()) * side,
    };
    let angle = 30.0 * PI / 180.0;
    Triangle {
        points: [apex, corner(angle), corner(-angle)],
        valid: true,
    }
}

#[no_mangle]
pub extern "C" fn tdesktop_editor_line_eraser_overlap(
    mask_position: Point,
    item_position: Point,
    mask_size: Point,
    item_size: Point,
    local_position: &mut Point,
) -> bool {
    let x = mask_position.x - item_position.x;
    let y = mask_position.y - item_position.y;
    let right = x + mask_size.x;
    let bottom = y + mask_size.y;
    *local_position = Point { x, y };
    x < right
        && y < bottom
        && item_size.x > 0.0
        && item_size.y > 0.0
        && x < item_size.x
        && y < item_size.y
        && right > 0.0
        && bottom > 0.0
}
