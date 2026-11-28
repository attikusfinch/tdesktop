/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/

use std::slice;

#[repr(C)]
#[derive(Clone, Copy)]
pub struct Point {
    x: f64,
    y: f64,
}

#[repr(C)]
#[derive(Clone, Copy)]
pub struct Sample {
    position: Point,
    pressure: f64,
    time: i64,
}

#[repr(C)]
pub struct Rect {
    x: f64,
    y: f64,
    width: f64,
    height: f64,
}

#[repr(C)]
pub struct Bounds {
    left: f64,
    top: f64,
    right: f64,
    bottom: f64,
}

#[no_mangle]
pub extern "C" fn tg_editor_stroke_steps(from: Point, to: Point, zoom: f64) -> i32 {
    let dx = to.x - from.x;
    let dy = to.y - from.y;
    let distance = (dx * dx + dy * dy).sqrt();
    let (minimum, maximum) = if zoom > 1.0 {
        (2.0 / zoom, 15.0 / zoom)
    } else {
        (2.0 * zoom, 15.0)
    };
    if distance < minimum {
        return 0;
    }
    if distance > maximum {
        let steps = (distance / maximum).ceil();
        if steps <= f64::from(i32::MAX) {
            return steps as i32;
        }
    }
    1
}

#[no_mangle]
pub unsafe extern "C" fn tg_editor_stroke_resample(
    from: Sample,
    to: Sample,
    output: *mut Sample,
    steps: i32,
) {
    let output = slice::from_raw_parts_mut(output, steps as usize);
    let (endpoint, intermediate) = output.split_last_mut().unwrap();
    *endpoint = to;
    for (index, sample) in intermediate.iter_mut().enumerate() {
        let t = (index + 1) as f64 / f64::from(steps);
        *sample = Sample {
            position: Point {
                x: from.position.x * (1.0 - t) + to.position.x * t,
                y: from.position.y * (1.0 - t) + to.position.y * t,
            },
            pressure: from.pressure,
            time: from.time + ((to.time - from.time) as f64 * t) as i64,
        };
    }
}

#[no_mangle]
pub unsafe extern "C" fn tg_editor_stroke_smooth(
    samples: *mut Sample,
    count: usize,
    render_start: usize,
) -> f64 {
    let samples = slice::from_raw_parts_mut(samples, count);
    if count >= 4 {
        for _ in 0..2 {
            let mut previous = samples[1].position;
            for index in 2..count - 1 {
                let current = samples[index].position;
                let next = samples[index + 1].position;
                samples[index].position = Point {
                    x: current.x * 0.5 + (previous.x + next.x) * 0.25,
                    y: current.y * 0.5 + (previous.y + next.y) * 0.25,
                };
                previous = current;
            }
        }
    }
    let rendered = &samples[render_start..];
    rendered
        .iter()
        .fold(0.0, |sum, sample| sum + sample.pressure)
        / rendered.len() as f64
}

fn minimum(a: f64, b: f64) -> f64 {
    if b < a {
        b
    } else {
        a
    }
}

fn maximum(a: f64, b: f64) -> f64 {
    if a < b {
        b
    } else {
        a
    }
}

fn clamp(value: f64, low: f64, high: f64) -> f64 {
    minimum(maximum(value, low), high)
}

#[no_mangle]
pub unsafe extern "C" fn tg_editor_stroke_expand_bounds(
    canvas: Bounds,
    content: Rect,
    margins: Bounds,
    point: Point,
    result: *mut Bounds,
) {
    let left = maximum(canvas.left, content.x);
    let top = maximum(canvas.top, content.y);
    *result = Bounds {
        left: clamp(point.x - margins.left, canvas.left, left),
        top: clamp(point.y - margins.top, canvas.top, top),
        right: clamp(
            point.x + margins.right,
            minimum(left + content.width, canvas.right),
            canvas.right,
        ),
        bottom: clamp(
            point.y + margins.bottom,
            minimum(top + content.height, canvas.bottom),
            canvas.bottom,
        ),
    };
}
