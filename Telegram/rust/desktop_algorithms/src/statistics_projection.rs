/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
use std::slice;

#[repr(C)]
pub struct ProjectionRange {
    start: usize,
    end: usize,
}

#[repr(C)]
pub struct ProjectionGeometry {
    x_min: f64,
    x_max: f64,
    y_min: f64,
    y_max: f64,
    width: f64,
    height: f64,
}

impl ProjectionGeometry {
    fn x(&self, percentage: f64) -> f64 {
        self.width * ((percentage - self.x_min) / (self.x_max - self.x_min))
    }

    fn y(&self, value: i64, ratio: f64) -> f64 {
        let percentage = (value as f64 * ratio - self.y_min) / (self.y_max - self.y_min);
        (1.0 - percentage) * self.height
    }
}

#[repr(C)]
pub struct ProjectedPoint {
    x: f64,
    y: f64,
}

#[repr(C)]
pub struct SelectedProjectionSample {
    value: i64,
    ratio: f64,
    y: f64,
}

#[no_mangle]
pub extern "C" fn tdesktop_statistics_projection_range(
    count: usize,
    min: f64,
    max: f64,
) -> ProjectionRange {
    let start = ((min - 2.0) as usize).min(count);
    let end = if max + 2.0 <= -1.0 {
        0
    } else {
        ((max + 2.0) as usize).saturating_add(1).min(count)
    };
    ProjectionRange { start, end }
}

#[no_mangle]
pub unsafe extern "C" fn tdesktop_statistics_project_polyline(
    percentages: *const f64,
    values: *const i64,
    count: usize,
    geometry: ProjectionGeometry,
    ratio: f64,
    points: *mut ProjectedPoint,
) -> usize {
    if count == 0 {
        return 0;
    }
    let percentages = slice::from_raw_parts(percentages, count);
    let values = slice::from_raw_parts(values, count);
    let mut written = 0;
    for (&percentage, &value) in percentages.iter().zip(values) {
        if value >= 0 {
            points.add(written).write(ProjectedPoint {
                x: geometry.x(percentage),
                y: geometry.y(value, ratio),
            });
            written += 1;
        }
    }
    written
}

#[no_mangle]
pub unsafe extern "C" fn tdesktop_statistics_project_selected(
    percentage: f64,
    geometry: ProjectionGeometry,
    samples: *mut SelectedProjectionSample,
    count: usize,
) -> f64 {
    if count != 0 {
        for sample in slice::from_raw_parts_mut(samples, count) {
            sample.y = geometry.y(sample.value, sample.ratio);
        }
    }
    geometry.x(percentage)
}

#[no_mangle]
pub unsafe extern "C" fn tdesktop_statistics_nearest_index(
    percentages: *const f64,
    count: usize,
    min: f64,
    max: f64,
    offset: f64,
    width: f64,
) -> i32 {
    if count == 0 || width < 0.0 || !(0.0..=width).contains(&offset) {
        return -1;
    }
    if count == 1 {
        return 0;
    }
    let percentages = slice::from_raw_parts(percentages, count);
    let ratio = if width == 0.0 { 0.0 } else { offset / width };
    // Match interpolateF, which computes its endpoint difference in float.
    let raw = f64::from(min as f32) + f64::from(max as f32 - min as f32) * ratio;
    let right = percentages.partition_point(|&value| value < raw);
    let mut nearest = match right {
        0 => 0,
        right if right == count => count - 1,
        right if percentages[right] - raw > raw - percentages[right - 1] => right - 1,
        right => right,
    };
    if percentages[nearest] > max {
        nearest = nearest.saturating_sub(1);
    } else if percentages[nearest] < min {
        nearest = (nearest + 1).min(count - 1);
    }
    nearest as i32
}

#[no_mangle]
pub extern "C" fn tdesktop_statistics_bar_hit_index(
    start: f64,
    end: f64,
    left_start: f64,
    step: f64,
    pointer: f64,
) -> i32 {
    if !(start <= end && step > 0.0) {
        return -1;
    }
    let count = ((end - start).ceil() as usize).saturating_add(1);
    let left = |offset: usize| left_start + ((start + offset as f64) - start) * step;
    let (mut lo, mut hi) = (0, count);
    while lo < hi {
        let mid = lo + (hi - lo) / 2;
        if pointer < left(mid) + step {
            hi = mid;
        } else {
            lo = mid + 1;
        }
    }
    let index = start + lo as f64;
    if lo < count && index <= end && pointer >= left(lo) {
        index as i32
    } else {
        -1
    }
}
