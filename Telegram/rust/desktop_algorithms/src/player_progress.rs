/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#[repr(C)]
pub struct Samples {
    position: i64,
    available_till: i64,
    progress: f64,
    available_till_progress: f64,
}

#[repr(C)]
pub struct TimeText {
    duration_ms: i64,
    display_seconds: i64,
}

#[no_mangle]
pub extern "C" fn tdesktop_player_progress_samples(
    position: i64,
    length: i64,
    received_till: i64,
    loaded_till_percent: f64,
    stopped_at_end: bool,
    stopped_or_stopping: bool,
) -> Samples {
    let position = if stopped_at_end {
        length
    } else if stopped_or_stopping {
        0
    } else {
        position
    };
    let received_till = if length != 0 && received_till > position {
        received_till
    } else {
        -1
    };
    let loaded_till = if loaded_till_percent != 0. {
        (loaded_till_percent * length as f64).floor() as i64
    } else {
        -1
    };
    let available_till = if length != 0 && loaded_till > position {
        received_till.max(loaded_till)
    } else {
        received_till
    };
    let progress = if position > length {
        1.
    } else if length != 0 {
        (position as f64 / length as f64).clamp(0., 1.)
    } else {
        0.
    };
    let available_till_progress = if available_till > position {
        (available_till as f64 / length as f64).clamp(0., 1.)
    } else {
        -1.
    };
    Samples {
        position,
        available_till,
        progress,
        available_till_progress,
    }
}

#[no_mangle]
pub extern "C" fn tdesktop_player_progress_animation_target(
    position: i64,
    length: i64,
    frequency: i32,
    horizon_ms: i64,
) -> f64 {
    let animated_position = position.saturating_add(i64::from(frequency) * horizon_ms / 1000);
    if length != 0 {
        let progress = animated_position as f64 / length as f64;
        if progress < 0. {
            0.
        } else {
            progress
        }
    } else {
        0.
    }
}

#[no_mangle]
pub extern "C" fn tdesktop_player_progress_time_text(
    position: i64,
    length: i64,
    frequency: i32,
    stopped_or_stopping: bool,
    fallback_duration_ms: i64,
) -> TimeText {
    let frequency = i64::from(frequency);
    if frequency == 0 {
        return TimeText {
            duration_ms: 0,
            display_seconds: 0,
        };
    }
    let display_samples = if !stopped_or_stopping {
        position
    } else if length != 0 {
        length
    } else {
        fallback_duration_ms * frequency / 1000
    };
    TimeText {
        duration_ms: length.checked_mul(1000).unwrap_or(0) / frequency,
        display_seconds: display_samples / frequency,
    }
}

#[no_mangle]
pub extern "C" fn tdesktop_player_progress_seek_position(progress: f64, duration_ms: i64) -> i64 {
    let position_ms = (progress * duration_ms as f64) as i64;
    position_ms.clamp(0, duration_ms.max(0))
}
