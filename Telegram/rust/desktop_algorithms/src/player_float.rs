/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#[repr(C)]
#[derive(Clone, Copy)]
pub struct Point {
    x: i32,
    y: i32,
}

#[repr(C)]
pub struct Rect {
    origin: Point,
    size: Point,
}

#[repr(C)]
pub struct NearestCorner {
    distance: i32,
    index: i32,
}

#[repr(i32)]
pub enum Side {
    Left,
    Top,
    Right,
    Bottom,
}

#[no_mangle]
pub extern "C" fn tdesktop_player_float_out_ratio(widget: Rect, parent: Rect) -> f64 {
    let left = parent.origin.x - widget.origin.x;
    let top = parent.origin.y - widget.origin.y;
    let right = widget.origin.x + widget.size.x - parent.origin.x - parent.size.x;
    let bottom = widget.origin.y + widget.size.y - parent.origin.y - parent.size.y;
    let mut ratio = 1.0_f64;
    for (overflow, extent) in [
        (left, widget.size.x),
        (top, widget.size.y),
        (right, widget.size.x),
        (bottom, widget.size.y),
    ] {
        if overflow > 0 {
            ratio = ratio.min(1.0 - f64::from(overflow) / f64::from(extent));
        }
    }
    ratio.clamp(0.0, 1.0)
}

#[no_mangle]
pub extern "C" fn tdesktop_player_float_position(
    section: Rect,
    size: Point,
    right: bool,
    bottom: bool,
) -> Point {
    let mut position = section.origin;
    if right {
        position.x = position.x + section.size.x - size.x;
    }
    if bottom {
        position.y = position.y + section.size.y - size.y;
    }
    position
}

#[no_mangle]
pub extern "C" fn tdesktop_player_float_nearest_corner(
    section: Rect,
    size: Point,
    center: Point,
    best_distance: i32,
) -> NearestCorner {
    let left = section.origin.x + size.x / 2;
    let right = section.origin.x + section.size.x - size.x / 2;
    let top = section.origin.y + size.y / 2;
    let bottom = section.origin.y + section.size.y - size.y / 2;
    let mut result = NearestCorner {
        distance: best_distance,
        index: -1,
    };
    for (index, (x, y)) in [(left, top), (right, top), (left, bottom), (right, bottom)]
        .into_iter()
        .enumerate()
    {
        let distance = (x - center.x).abs() + (y - center.y).abs();
        if distance < result.distance {
            result = NearestCorner {
                distance,
                index: index as i32,
            };
        }
    }
    result
}

#[no_mangle]
pub extern "C" fn tdesktop_player_float_side(center: Point, parent_size: Point) -> Side {
    let left = center.x.abs();
    let right = (parent_size.x - center.x).abs();
    let top = center.y.abs();
    let bottom = (parent_size.y - center.y).abs();
    if left < right && left < top && left < bottom {
        Side::Left
    } else if right < top && right < bottom {
        Side::Right
    } else if top < bottom {
        Side::Top
    } else {
        Side::Bottom
    }
}

#[no_mangle]
pub extern "C" fn tdesktop_player_float_hidden_position(
    mut position: Point,
    size: Point,
    side: Side,
    parent_extent: i32,
) -> Point {
    match side {
        Side::Left => position.x = -size.x,
        Side::Top => position.y = -size.y,
        Side::Right => position.x = parent_extent,
        Side::Bottom => position.y = parent_extent,
    }
    position
}

#[no_mangle]
pub extern "C" fn tdesktop_player_float_interpolate(from: Point, to: Point, ratio: f64) -> Point {
    let coordinate = |a, b| (f64::from(a) + f64::from(b - a) * ratio).round() as i32;
    Point {
        x: coordinate(from.x, to.x),
        y: coordinate(from.y, to.y),
    }
}
