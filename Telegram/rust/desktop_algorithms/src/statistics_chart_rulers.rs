/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
const MAX_LINES: i64 = 6;
const STEP: f64 = 5.0;

#[repr(C)]
#[derive(Clone, Copy, Default)]
struct Tick {
    absolute_value: i64,
    relative_value: f64,
    scaled_value: i64,
    has_caption: bool,
    has_scaled_caption: bool,
}

#[repr(C)]
pub struct Rulers {
    ticks: [Tick; 7],
    count: i32,
}

#[no_mangle]
pub extern "C" fn tdesktop_statistics_chart_rulers(
    max_height: i64,
    mut min_height: i64,
    use_min_height: bool,
    right_ratio: f64,
) -> Rulers {
    let mut ticks = [Tick::default(); 7];
    let count = if !use_min_height {
        let value = if max_height > 100 && (max_height as f64 / STEP) as i64 % 10 != 0 {
            (max_height / 10 + 1).saturating_mul(10)
        } else {
            max_height
        };
        let step = ((value as f64 / STEP).ceil() as i64).max(1);
        let count = line_count(value);
        for (i, tick) in ticks[..count].iter_mut().enumerate().skip(1) {
            tick.absolute_value = (i as i64).saturating_mul(step);
            tick.has_caption = true;
        }
        count
    } else {
        let diff = max_height.saturating_sub(min_height);
        let (count, step) = if diff == 0 {
            min_height = min_height.saturating_sub(1);
            ((MAX_LINES / 2) as usize, 1.0)
        } else if diff < MAX_LINES {
            (line_count(diff), 1.0)
        } else if diff / 2 < MAX_LINES {
            (line_count(diff), 2.0)
        } else {
            (MAX_LINES as usize, diff as f64 / STEP)
        };
        let span = ((count - 1) as f64 * step) as i64;
        let skip_float_values = step / right_ratio < 1.0;
        for (i, tick) in ticks[..count].iter_mut().enumerate() {
            let offset = i as f64 * step;
            let value = offset as i64;
            tick.absolute_value = min_height.saturating_add(value);
            tick.relative_value = 1.0 - value as f64 / span as f64;
            tick.has_caption = true;
            if right_ratio > 0.0 {
                let scaled = (min_height as f64 + offset) / right_ratio;
                tick.scaled_value = scaled as i64;
                tick.has_scaled_caption =
                    !skip_float_values || scaled - (tick.scaled_value as f64) < 0.01;
            }
        }
        count
    };
    Rulers {
        ticks,
        count: count as i32,
    }
}

fn line_count(value: i64) -> usize {
    if value < MAX_LINES {
        2.max(value + 1) as usize
    } else if value / 2 < MAX_LINES {
        (value / 2 + value % 2 + 1) as usize
    } else {
        MAX_LINES as usize
    }
}

#[no_mangle]
pub extern "C" fn tdesktop_statistics_chart_ruler_relative(
    absolute_value: f64,
    max_height: i64,
    min_height: i64,
) -> f64 {
    1.0 - (absolute_value - min_height as f64) / max_height.saturating_sub(min_height) as f64
}
