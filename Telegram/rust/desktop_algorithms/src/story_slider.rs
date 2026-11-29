/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/

#[repr(C)]
pub struct Selection {
    index: i32,
    total: i32,
}

#[repr(C)]
pub struct Segment {
    left: f64,
    width: f64,
    height: f64,
}

#[repr(C)]
pub struct Layout {
    count: i32,
    active_left: i32,
    active_width: i32,
}

#[repr(C)]
pub struct Fill {
    active_width: f64,
    inactive_left: f64,
    inactive_width: f64,
}

#[no_mangle]
pub extern "C" fn tdesktop_story_slider_normalize(index: i32, total: i32) -> Selection {
    let total = total.max(1);
    Selection {
        index: index.clamp(0, total - 1),
        total,
    }
}

/// # Safety
///
/// Selection must be normalized. The output must point to at least
/// selection.total initialized, writable segments, valid for this call.
/// Single must be positive and skip nonnegative.
#[no_mangle]
pub unsafe extern "C" fn tdesktop_story_slider_layout(
    selection: Selection,
    width: i32,
    single: i32,
    skip: i32,
    segments: *mut Segment,
) -> Layout {
    let max = (width + skip) / (single + skip);
    let mut result = Layout {
        count: 0,
        active_left: 0,
        active_width: 0,
    };
    if max <= 0 {
        return result;
    }

    let count = selection.total.min(max);
    let segments = unsafe { std::slice::from_raw_parts_mut(segments, count as usize) };
    let one = f64::from(width - (count - 1) * skip) / f64::from(count);
    let mut left = 0.0;
    result.count = count;
    for (i, segment) in segments.iter_mut().enumerate() {
        *segment = Segment {
            left,
            width: one,
            height: f64::from(single),
        };
        if i == selection.index as usize {
            let from = left.floor() as i32;
            result.active_left = from;
            result.active_width = (left + one).ceil() as i32 - from;
        }
        left += one + f64::from(skip);
    }
    result
}

#[no_mangle]
pub extern "C" fn tdesktop_story_slider_fill(
    progress: f64,
    left: f64,
    width: f64,
    height: f64,
) -> Fill {
    let scaled = width * progress;
    // Match std::max(scaled, height), including its first-argument NaN.
    let active_width = if scaled < height { height } else { scaled };
    Fill {
        active_width,
        inactive_left: left + active_width - height,
        inactive_width: width - active_width + height,
    }
}
