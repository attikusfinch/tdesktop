/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
use crate::player_progress::tdesktop_player_progress_animation_target;

#[no_mangle]
pub extern "C" fn tdesktop_media_playback_progress_changed(
    length: i64,
    previous_length: i64,
    position: i64,
    previous_position: i64,
    was_loading: bool,
) -> bool {
    length != previous_length || position != previous_position || was_loading
}

#[no_mangle]
pub extern "C" fn tdesktop_media_playback_progress_target(
    length: i64,
    previous_length: i64,
    position: i64,
    previous_position: i64,
    frequency: i32,
    duration_ms: i64,
    current: f64,
    progress: f64,
) -> AnimationTarget {
    let target =
        tdesktop_player_progress_animation_target(position, length, frequency, duration_ms);
    let animated = length != 0
        && previous_length != 0
        && target > current
        && position > previous_position
        && i128::from(position) < i128::from(previous_position) + i128::from(frequency);
    AnimationTarget {
        value: if animated { target } else { progress },
        animated,
    }
}

#[repr(C)]
pub struct AnimationTarget {
    value: f64,
    animated: bool,
}

#[repr(i32)]
pub enum AvailableUpdate {
    Retarget,
    StartFromProgress,
    Clear,
}

#[no_mangle]
pub extern "C" fn tdesktop_media_playback_progress_available_update(
    value: f64,
    current_available: f64,
    current_progress: f64,
) -> AvailableUpdate {
    if value > current_available && current_available > 0. {
        AvailableUpdate::Retarget
    } else if value > current_progress {
        AvailableUpdate::StartFromProgress
    } else {
        AvailableUpdate::Clear
    }
}

#[no_mangle]
pub extern "C" fn tdesktop_media_playback_progress_fraction(
    now: f64,
    started: i64,
    duration_ms: i64,
    disabled: bool,
) -> f64 {
    if disabled {
        1.
    } else {
        (now - started as f64) / duration_ms as f64
    }
}
