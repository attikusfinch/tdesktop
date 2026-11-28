/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
use std::slice;

#[repr(C)]
pub struct Pair {
    first: f64,
    second: f64,
}

#[no_mangle]
pub unsafe extern "C" fn tdesktop_statistics_stack_left_start_and_step(
    percentages: *const f64,
    count: usize,
    min: f64,
    max: f64,
    rect_x: i32,
    rect_width: i32,
    start_index: f64,
) -> Pair {
    if count < 2 {
        return Pair {
            first: f64::from(rect_x),
            second: if count == 0 {
                0.0
            } else {
                f64::from(rect_width)
            },
        };
    }
    let percentages = slice::from_raw_parts(percentages, count);
    let full_width = f64::from(rect_width) / (max - min);
    let offset = full_width * min;
    let second = percentages[1];
    let point_width = second * full_width;
    let width = full_width - point_width;
    Pair {
        first: f64::from(rect_x) + percentages[(start_index as usize).min(count - 1)] * width
            - offset,
        second: second * width,
    }
}

#[no_mangle]
pub unsafe extern "C" fn tdesktop_statistics_stack_find_x_indices(
    percentages: *const f64,
    count: usize,
    raw_min: f64,
    raw_max: f64,
    zoom_min: f64,
    zoom_max: f64,
) -> Pair {
    if count < 2 {
        return Pair {
            first: 0.0,
            second: 0.0,
        };
    }
    let zoom_min = zoom_min.max(0.0).min((count - 1) as f64);
    let zoom_max = zoom_max.max(zoom_min).min((count - 1) as f64);
    let percentages = slice::from_raw_parts(percentages, count);
    let first = percentages[zoom_min as usize];
    let last = percentages[zoom_max as usize];
    // interpolateF takes float endpoints and subtracts them before promotion.
    let a = first as f32;
    let delta = f64::from(last as f32 - a);
    let interpolate = |ratio| f64::from(a) + delta * ratio;
    // Shift the right edge left unless the zoom reaches the final point.
    let offset = if last == 1.0 { 0 } else { -1 };
    let right_shrink = if raw_max == 1.0 && last != 1.0 {
        1.0
    } else {
        0.0
    };
    let upper = zoom_min.max(zoom_max - right_shrink);
    let clamp = |index: isize| ((index + offset) as f64).clamp(zoom_min, upper);
    let min_limit = interpolate(raw_min);
    let max_limit = interpolate(raw_max);
    let mut min_index = -1;
    let mut max_index = count as isize;
    for (i, &value) in percentages.iter().enumerate() {
        if min_index < 0 && value > min_limit {
            min_index = i as isize;
        }
        if max_index == count as isize && value > max_limit {
            max_index = i as isize;
        }
        if min_index >= 0 && max_index < count as isize {
            break;
        }
    }
    Pair {
        first: clamp(min_index),
        second: clamp(max_index),
    }
}

#[repr(C)]
pub struct PiePart {
    rounded_percentage: f64,
    stacked_angle: f64,
    display_percentage: i32,
}

fn pie_parts(sums: &[f64], total: f64, round: bool, parts: &mut [PiePart]) -> bool {
    let mut stacked = 0.0;
    let mut sum_diffs = 0.0;
    let mut largest_diff = 0.0;
    let mut adjusted_index = None;
    let mut single_part = false;
    for (index, (&sum, part)) in sums.iter().zip(parts.iter_mut()).enumerate() {
        let raw = if total != 0.0 { sum / total } else { 0.0 };
        let rounded = if round {
            0.01 * (raw * 100.0).round()
        } else {
            raw
        };
        let diff = raw - rounded;
        sum_diffs += diff;
        if largest_diff < diff.abs() {
            largest_diff = diff.abs();
            adjusted_index = Some(index);
        }
        stacked += rounded;
        *part = PiePart {
            rounded_percentage: rounded,
            stacked_angle: stacked * 360.0 - 180.0,
            display_percentage: (rounded * 100.0) as i32,
        };
        single_part |= rounded == 1.0;
    }

    if let Some(index) = adjusted_index.filter(|_| round) {
        let part = &mut parts[index];
        part.rounded_percentage += sum_diffs;
        part.display_percentage = (part.rounded_percentage * 100.0) as i32;
        let angle_shrink = sum_diffs * 360.0;
        for part in parts {
            part.stacked_angle += angle_shrink;
        }
    }
    single_part
}

#[no_mangle]
pub unsafe extern "C" fn tdesktop_statistics_pie_parts(
    sums: *const f64,
    count: usize,
    total: f64,
    round: bool,
    parts: *mut PiePart,
) -> bool {
    if count == 0 {
        return false;
    }
    pie_parts(
        slice::from_raw_parts(sums, count),
        total,
        round,
        slice::from_raw_parts_mut(parts, count),
    )
}

#[repr(C)]
pub struct PieLine {
    values: *const i64,
    count: usize,
    alpha: f64,
}

#[no_mangle]
pub unsafe extern "C" fn tdesktop_statistics_pie_parts_by_indices(
    lines: *const PieLine,
    count: usize,
    min: f64,
    max: f64,
    filtered: bool,
    parts: *mut PiePart,
) -> bool {
    if count == 0 {
        return false;
    }
    let lines = slice::from_raw_parts(lines, count);
    let mut sums = Vec::with_capacity(count);
    let mut total = 0.0;
    for line in lines {
        let mut sum = 0i64;
        let mut i = min;
        while i <= max && i > -1.0 && (i as usize) < line.count {
            sum = sum.wrapping_add(*line.values.add(i as usize));
            i += 1.0;
        }
        if filtered {
            sum = (sum as f64 * line.alpha) as i64;
        }
        let sum = sum as f64;
        total += sum;
        sums.push(sum);
    }
    pie_parts(&sums, total, true, slice::from_raw_parts_mut(parts, count))
}
