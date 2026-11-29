/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
use std::ffi::c_void;

const MIN_CONTENT_WIDTH: i32 = 20;

#[repr(C)]
pub struct Size {
    width: i32,
    height: i32,
}

#[repr(C)]
pub struct Frames {
    from: i32,
    to: i32,
}

#[repr(C)]
#[derive(Clone, Copy)]
pub struct Line {
    left: f64,
    top: f64,
    right: f64,
    bottom: f64,
}

#[repr(u8)]
enum PathOp {
    Move,
    Line,
    Quad,
    RoundedRect,
    Close,
    AddGroup,
}

type Emit = extern "C" fn(*mut c_void, u8, f64, f64, f64, f64, f64);

#[no_mangle]
pub extern "C" fn tdesktop_editor_text_pixels(size: f64) -> i32 {
    (size as i32).max(1)
}

#[no_mangle]
pub extern "C" fn tdesktop_editor_text_padding(size: f64, style: u8) -> i32 {
    match style {
        0 | 1 | 3 => (size * 0.4) as i32,
        _ => 0,
    }
}

#[no_mangle]
pub extern "C" fn tdesktop_editor_text_max_width(short_side: i32, padding: i32) -> i32 {
    ((f64::from(short_side) * 0.8) as i32 - 2 * padding).max(MIN_CONTENT_WIDTH)
}

#[no_mangle]
pub extern "C" fn tdesktop_editor_text_measured(width: f64, height: f64) -> Size {
    Size {
        width: (width.ceil() as i32).max(MIN_CONTENT_WIDTH),
        height: height.ceil() as i32,
    }
}

#[no_mangle]
pub extern "C" fn tdesktop_editor_text_offset(width: i32, line: f64, alignment: u8) -> f64 {
    match alignment {
        0 => (f64::from(width) - line) / 2.0,
        2 => f64::from(width) - line,
        _ => 0.0,
    }
}

#[no_mangle]
pub extern "C" fn tdesktop_editor_text_next_alignment(alignment: u8) -> u8 {
    match alignment {
        1 => 0,
        0 => 2,
        _ => 1,
    }
}

#[no_mangle]
pub extern "C" fn tdesktop_editor_text_rest_frame(alignment: u8) -> i32 {
    match alignment {
        1 => 20,
        2 => 40,
        _ => 0,
    }
}

#[no_mangle]
pub extern "C" fn tdesktop_editor_text_frames(from: u8, to: u8) -> Frames {
    let (from, to) = match (from, to) {
        (1, 0) => (20, 0),
        (1, _) => (20, 40),
        (0, 1) => (0, 20),
        (0, _) => (60, 40),
        (_, 1) => (40, 20),
        _ => (40, 60),
    };
    Frames { from, to }
}

#[no_mangle]
pub extern "C" fn tdesktop_editor_text_color(
    red: i32,
    green: i32,
    blue: i32,
    style: u8,
    background: bool,
) -> i32 {
    // -1 means return the original QColor, retaining its color spec and precision.
    let brightness =
        (f64::from(red) * 0.2126 + f64::from(green) * 0.7152 + f64::from(blue) * 0.0722) / 255.0;
    match (background, style) {
        (false, 0) => {
            if brightness >= 0.721 {
                0x00FF
            } else {
                0xFFFF
            }
        }
        (true, 1 | 3) => {
            let value = if brightness >= 0.25 { 0 } else { 255 };
            let alpha = if style == 1 { 0x99 } else { 255 };
            (value << 8) | alpha
        }
        (true, 2) => 0,
        _ => return -1,
    }
}

#[no_mangle]
pub extern "C" fn tdesktop_editor_text_min_font(size: f64) -> f64 {
    if size < 1.0 {
        1.0
    } else {
        size
    }
}

#[no_mangle]
pub extern "C" fn tdesktop_editor_text_edit_scale(
    natural_width: i32,
    size: f64,
    handle_margin: f64,
) -> f64 {
    if natural_width <= 0 {
        return 1.0;
    }
    tdesktop_editor_text_min_font(size - handle_margin) / f64::from(natural_width)
}

#[no_mangle]
pub extern "C" fn tdesktop_editor_text_should_bake(empty: bool, factor: f64) -> bool {
    !empty && !((factor - 1.0).abs() < 0.001)
}

fn merge_edges(previous: &mut Line, current: &mut Line, radius: f64) -> bool {
    let merge_left = (previous.left - current.left).abs() < radius;
    let merge_right = (previous.right - current.right).abs() < radius;
    if merge_left {
        previous.left = previous.left.min(current.left);
        current.left = previous.left;
    }
    if merge_right {
        previous.right = previous.right.max(current.right);
        current.right = previous.right;
    }
    merge_left || merge_right
}

fn merge_at(rects: &mut [Line], i: usize, radius: f64) -> bool {
    let (before, after) = rects.split_at_mut(i);
    merge_edges(&mut before[i - 1], &mut after[0], radius)
}

fn background_group(lines: &[Line], radius: f64, emit: impl Fn(PathOp, f64, f64, f64, f64, f64)) {
    let first = lines[0];
    if lines.len() == 1 {
        let left = first.left - radius;
        emit(
            PathOp::RoundedRect,
            left,
            first.top,
            (first.right + radius) - left,
            first.bottom - first.top,
            radius,
        );
        emit(PathOp::AddGroup, 0.0, 0.0, 0.0, 0.0, 0.0);
        return;
    }

    let mut rects = lines.to_vec();
    for rect in &mut rects {
        rect.left -= radius;
        rect.right += radius;
    }
    for i in 1..rects.len() {
        rects[i - 1].bottom = rects[i].top;
    }
    let merge_radius = radius * 1.5;
    for i in 1..rects.len() {
        if merge_at(&mut rects, i, merge_radius) {
            for j in (1..=i).rev() {
                merge_at(&mut rects, j, merge_radius);
            }
        }
    }

    let first = rects[0];
    let last = rects[rects.len() - 1];
    let mut vertices = vec![(first.left, first.top), (first.right, first.top)];
    for pair in rects.windows(2) {
        let [previous, current] = [pair[0], pair[1]];
        if (current.right - previous.right).abs() > 0.5 {
            vertices.push((previous.right, current.top));
            vertices.push((current.right, current.top));
        }
    }
    vertices.push((last.right, last.bottom));
    vertices.push((last.left, last.bottom));
    for pair in rects.windows(2).rev() {
        let [current, next] = [pair[0], pair[1]];
        if (current.left - next.left).abs() > 0.5 {
            vertices.push((next.left, next.top));
            vertices.push((current.left, next.top));
        }
    }

    let n = vertices.len();
    for (i, &(x, y)) in vertices.iter().enumerate() {
        let (prev_x, prev_y) = vertices[(i + n - 1) % n];
        let (next_x, next_y) = vertices[(i + 1) % n];
        let (dx1, dy1) = (x - prev_x, y - prev_y);
        let (dx2, dy2) = (next_x - x, next_y - y);
        let len1 = (dx1 * dx1 + dy1 * dy1).sqrt();
        let len2 = (dx2 * dx2 + dy2 * dy2).sqrt();
        let op = if i == 0 { PathOp::Move } else { PathOp::Line };
        if len1 < 0.1 || len2 < 0.1 {
            emit(op, x, y, 0.0, 0.0, 0.0);
            continue;
        }
        let r = radius.min(len1 / 2.0).min(len2 / 2.0);
        emit(op, x - dx1 / len1 * r, y - dy1 / len1 * r, 0.0, 0.0, 0.0);
        emit(
            PathOp::Quad,
            x,
            y,
            x + dx2 / len2 * r,
            y + dy2 / len2 * r,
            0.0,
        );
    }
    emit(PathOp::Close, 0.0, 0.0, 0.0, 0.0, 0.0);
    emit(PathOp::AddGroup, 0.0, 0.0, 0.0, 0.0, 0.0);
}

// The caller owns the lines and callback context for the duration of this call.
#[no_mangle]
pub unsafe extern "C" fn tdesktop_editor_text_background(
    lines: *const Line,
    count: usize,
    size: f64,
    context: *mut c_void,
    emit: Emit,
) {
    if count == 0 {
        return;
    }
    let lines = unsafe { std::slice::from_raw_parts(lines, count) };
    let radius = size * (1.0 / 3.0);
    for group in lines.split(|line| (line.right - line.left) < 1.0) {
        if !group.is_empty() {
            background_group(group, radius, |op, x, y, a, b, r| {
                emit(context, op as u8, x, y, a, b, r);
            });
        }
    }
}
