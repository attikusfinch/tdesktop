/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#[no_mangle]
pub extern "C" fn tdesktop_player_stream_saved_position(
    position: i64,
    length: i64,
    frequency: i32,
    is_video: bool,
    paused_at_end_or_stopped: bool,
    time_unknown: i64,
) -> i64 {
    let limit_seconds = if is_video { 60 } else { 20 * 60 };
    let frequency = i64::from(frequency);
    if position == time_unknown
        || length == time_unknown
        || paused_at_end_or_stopped
        || frequency == 0
        || length < limit_seconds * frequency
    {
        0
    } else {
        (position / frequency) * 1000
    }
}

#[no_mangle]
pub extern "C" fn tdesktop_player_stream_seek_target(
    progress: f64,
    first_duration: i64,
    second_duration: i64,
    duration_unavailable: i64,
) -> f64 {
    for duration in [first_duration, second_duration] {
        if duration > 0 && duration != duration_unavailable {
            return progress.clamp(0., 1.) * duration as f64;
        }
    }
    -1.
}
