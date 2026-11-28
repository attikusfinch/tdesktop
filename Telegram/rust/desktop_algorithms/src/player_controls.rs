/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
const SKIP_MS: i64 = 15_000;

#[repr(u8)]
enum RateAction {
    Unchanged,
    Restore,
    Audio,
    Video,
}

#[repr(C)]
pub struct RateRequest {
    rate: f64,
    action: RateAction,
}

#[repr(u8)]
enum VolumeAction {
    Unchanged,
    Audio,
    RememberAudio,
    Video,
}

#[repr(C)]
pub struct VolumeRequest {
    volume: f64,
    action: VolumeAction,
}

#[no_mangle]
pub extern "C" fn tdesktop_player_controls_skip(
    position: i64,
    duration: i64,
    forward: bool,
) -> i64 {
    if duration <= 0 {
        return -1;
    }
    let delta = if forward { SKIP_MS } else { -SKIP_MS };
    position.saturating_add(delta).clamp(0, duration)
}

#[no_mangle]
pub extern "C" fn tdesktop_player_controls_rate_request(
    rate: f64,
    actual: f64,
    minimum: f64,
    maximum: f64,
    video: bool,
    video_controllable: bool,
) -> RateRequest {
    let action = if rate == actual {
        RateAction::Unchanged
    } else if !rate.is_finite() || rate <= 0.0 || (video && !video_controllable) {
        RateAction::Restore
    } else {
        return RateRequest {
            rate: rate.clamp(minimum, maximum),
            action: if video {
                RateAction::Video
            } else {
                RateAction::Audio
            },
        };
    };
    RateRequest { rate, action }
}

#[no_mangle]
pub extern "C" fn tdesktop_player_controls_volume_request(
    volume: f64,
    fallback: f64,
    current: f64,
    video: bool,
) -> VolumeRequest {
    let volume = if volume.is_nan() {
        fallback
    } else {
        volume.clamp(0.0, 1.0)
    };
    let action = if volume == current {
        VolumeAction::Unchanged
    } else if video {
        VolumeAction::Video
    } else if volume > 0.0 {
        VolumeAction::RememberAudio
    } else {
        VolumeAction::Audio
    };
    VolumeRequest { volume, action }
}
