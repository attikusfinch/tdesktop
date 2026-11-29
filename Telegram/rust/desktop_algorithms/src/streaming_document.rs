/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/

const UNKNOWN: i64 = i64::MIN;
const DURATION_UNAVAILABLE: i64 = i64::MAX;
const UPGRADE_BUFFER_MS: i64 = 4_000;
const UPGRADE_SPEED_MULTIPLIER: f64 = 1.2;
const WAITING_FAST_MS: i64 = 200;
const WAITING_SHOW_MS: i64 = 500;
const WAITING_DELAY_MS: i64 = 500;

#[repr(i32)]
#[derive(PartialEq)]
pub enum QualityCheck {
    Higher,
    Lower,
    HigherThenLower,
}

#[repr(C)]
pub struct QualityDescriptor {
    size_in_bytes: u32,
    height: u32,
}

#[repr(C)]
pub struct QualityState {
    duration: i64,
    position: i64,
    received_till: i64,
    file_size: i64,
    playback_speed: f64,
    bytes_per_second: i32,
    unreliable: bool,
    waiting: bool,
    radial_animating: bool,
}

#[repr(C)]
#[derive(Default)]
pub struct WaitingAction {
    delay: i64,
    fade_duration: i64,
    cancel_timer: bool,
}

#[no_mangle]
pub unsafe extern "C" fn tg_streaming_document_quality(
    check: QualityCheck,
    state: QualityState,
    qualities: *const QualityDescriptor,
    count: usize,
) -> i64 {
    if count == 0 || state.bytes_per_second == 0 {
        return 0;
    }
    let higher = check != QualityCheck::Lower
        && !state.unreliable
        && state.duration != UNKNOWN
        && state.duration != DURATION_UNAVAILABLE
        && state.position != UNKNOWN
        && state.received_till != UNKNOWN
        && state.received_till
            >= state
                .duration
                .min(state.position.saturating_add(UPGRADE_BUFFER_MS));
    let lower = check != QualityCheck::Higher && state.waiting && state.radial_animating;
    if !higher && !lower {
        return 0;
    }
    if !(0..=i64::from(u32::MAX)).contains(&state.file_size) {
        return -1;
    }
    // The caller borrows its descriptor vector for this call.
    let qualities = unsafe { std::slice::from_raw_parts(qualities, count) };
    let file_size = state.file_size as u32;
    if higher {
        let duration = state.duration as f64 / 1000.;
        let multiplier = state.playback_speed * UPGRADE_SPEED_MULTIPLIER;
        let mut size = file_size;
        let mut height = 0;
        for quality in qualities {
            let per_second = f64::from(quality.size_in_bytes) / duration;
            if quality.size_in_bytes > size
                && f64::from(state.bytes_per_second) >= per_second * multiplier
            {
                size = quality.size_in_bytes;
                height = quality.height;
            }
        }
        if height != 0 {
            return i64::from(height);
        }
    }
    if lower {
        let mut size = 0;
        let mut height = 0;
        for quality in qualities {
            if quality.size_in_bytes < file_size && quality.size_in_bytes > size {
                size = quality.size_in_bytes;
                height = quality.height;
            }
        }
        return i64::from(height);
    }
    0
}

#[no_mangle]
pub extern "C" fn tg_streaming_document_waiting_change(
    was_waiting: bool,
    waiting: bool,
    radial_animating: bool,
) -> WaitingAction {
    if was_waiting == waiting {
        WaitingAction::default()
    } else if radial_animating {
        WaitingAction {
            delay: 0,
            fade_duration: WAITING_FAST_MS,
            cancel_timer: true,
        }
    } else if waiting {
        WaitingAction {
            delay: WAITING_DELAY_MS,
            fade_duration: WAITING_SHOW_MS,
            cancel_timer: false,
        }
    } else {
        WaitingAction {
            cancel_timer: true,
            ..WaitingAction::default()
        }
    }
}

#[no_mangle]
pub extern "C" fn tg_streaming_document_waiting_active(waiting: bool, fading: bool) -> bool {
    waiting || fading
}
