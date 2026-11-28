/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
use std::slice;

#[repr(C)]
#[derive(Clone, Copy)]
pub struct Range {
    min: i64,
    max: i64,
}

#[repr(C)]
pub struct Zoom {
    min: usize,
    max: usize,
}

#[no_mangle]
pub unsafe extern "C" fn tdesktop_statistics_chart_round_column(
    values: *const f64,
    size: usize,
    rounded: *mut i64,
) -> Range {
    let mut range = Range {
        min: i64::MAX,
        max: 0,
    };
    if size == 0 {
        return range;
    }
    let values = unsafe { slice::from_raw_parts(values, size) };
    let rounded = unsafe { slice::from_raw_parts_mut(rounded, size) };
    for (&value, output) in values.iter().zip(rounded) {
        *output = value.round() as i64;
        range.min = range.min.min(*output);
        range.max = range.max.max(*output);
    }
    range
}

#[no_mangle]
pub unsafe extern "C" fn tdesktop_statistics_chart_merge_ranges(
    ranges: *const Range,
    size: usize,
    mut initial: Range,
) -> Range {
    if size != 0 {
        for range in unsafe { slice::from_raw_parts(ranges, size) } {
            initial.min = initial.min.min(range.min);
            initial.max = initial.max.max(range.max);
        }
    }
    initial
}

#[no_mangle]
pub unsafe extern "C" fn tdesktop_statistics_chart_normalize_axis(
    x: *const f64,
    size: usize,
    time_step: f64,
    percentages: *mut f64,
) -> f64 {
    if size == 0 {
        return 0.0;
    }
    let x = unsafe { slice::from_raw_parts(x, size) };
    let percentages = unsafe { slice::from_raw_parts_mut(percentages, size) };
    let start = x[0];
    let span = x[size - 1] - start;
    let step = time_step / span;
    if size == 1 {
        percentages[0] = 1.0;
        1.0
    } else if span > 0.0 && span.is_finite() && step.is_finite() && step > 0.0 {
        for (&value, percentage) in x.iter().zip(percentages) {
            *percentage = (value - start) / span;
        }
        step
    } else {
        let intervals = (size - 1) as f64;
        for (index, percentage) in percentages.iter_mut().enumerate() {
            *percentage = index as f64 / intervals;
        }
        1.0 / intervals
    }
}

#[no_mangle]
pub unsafe extern "C" fn tdesktop_statistics_chart_default_zoom(
    x: *const f64,
    size: usize,
    first: f64,
    last: f64,
) -> Zoom {
    if size == 0 {
        return Zoom { min: 0, max: 0 };
    }
    let x = unsafe { slice::from_raw_parts(x, size) };
    let mut start = 0;
    let mut end = size - 1;
    for (index, &value) in x.iter().enumerate() {
        if value == first {
            start = index;
        }
        if value == last {
            end = index;
        }
    }
    Zoom {
        min: start.min(end),
        max: start.max(end),
    }
}

fn axis_search(values: &[f64], mut left: usize, target: f64) -> Result<usize, usize> {
    let mut end = values.len();
    while left < end {
        let middle = left + (end - left - 1) / 2;
        let value = values[middle];
        if target == value {
            return Ok(middle);
        } else if target < value {
            end = middle;
        } else {
            left = middle + 1;
        }
    }
    Err(left)
}

#[no_mangle]
pub unsafe extern "C" fn tdesktop_statistics_chart_start_index(
    percentages: *const f64,
    size: usize,
    value: f64,
) -> i32 {
    if size < 2 || value == 0.0 {
        return 0;
    }
    let values = unsafe { slice::from_raw_parts(percentages, size) };
    match axis_search(values, 0, value) {
        Ok(index) => index as i32,
        Err(next) => next.min(size - 1) as i32,
    }
}

#[no_mangle]
pub unsafe extern "C" fn tdesktop_statistics_chart_end_index(
    percentages: *const f64,
    size: usize,
    left: i32,
    value: f64,
) -> i32 {
    if size == 0 {
        return -1;
    }
    if value == 1.0 {
        return (size - 1) as i32;
    }
    let values = unsafe { slice::from_raw_parts(percentages, size) };
    let start = (left.max(0) as usize).min(size - 1);
    match axis_search(values, start, value) {
        Ok(index) => index as i32,
        Err(next) => next.saturating_sub(1).max(start) as i32,
    }
}
