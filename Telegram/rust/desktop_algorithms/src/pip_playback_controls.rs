/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/

#[repr(i32)]
#[derive(Clone, Copy, PartialEq, Eq)]
pub enum OverState {
    None,
    Close,
    Enlarge,
    Playback,
    VolumeToggle,
    VolumeController,
    Other,
    // A press outside the panel still records None until release.
    Unpressed,
}

impl OverState {
    fn shown(self) -> Self {
        match self {
            Self::VolumeController => Self::VolumeToggle,
            state => state,
        }
    }
}

#[repr(i32)]
pub enum ReleaseAction {
    Seek,
    Volume,
    Cancel,
    Close,
    Enlarge,
    ToggleVolume,
    TogglePlayback,
    Remember,
}

#[repr(i32)]
pub enum PlaybackAction {
    Close,
    Restart,
    Resume,
    Pause,
}

#[repr(C)]
pub struct HoverUpdate {
    previous_shown: OverState,
    changed: bool,
    visibility_changed: bool,
    visible: bool,
}

#[repr(C)]
pub struct PlaybackTimes {
    duration_ms: i64,
    position: i64,
}

#[repr(C)]
pub struct PlaybackSeconds {
    elapsed: i64,
    remaining: i64,
}

#[no_mangle]
pub extern "C" fn tg_pip_hit_state(
    inside: bool,
    close: bool,
    enlarge: bool,
    playback: bool,
    volume_toggle: bool,
    volume_controller: bool,
) -> OverState {
    if !inside {
        OverState::None
    } else if close {
        OverState::Close
    } else if enlarge {
        OverState::Enlarge
    } else if playback {
        OverState::Playback
    } else if volume_toggle {
        OverState::VolumeToggle
    } else if volume_controller {
        OverState::VolumeController
    } else {
        OverState::Other
    }
}

#[no_mangle]
pub extern "C" fn tg_pip_hover_update(previous: OverState, next: OverState) -> HoverUpdate {
    let previous_shown = previous.shown();
    let visible = next.shown() != OverState::None;
    HoverUpdate {
        previous_shown,
        changed: previous != next,
        visibility_changed: (previous_shown != OverState::None) != visible,
        visible,
    }
}

#[no_mangle]
pub extern "C" fn tg_pip_shown_active(over: OverState, pressed: OverState) -> OverState {
    if pressed == OverState::Unpressed {
        over.shown()
    } else {
        pressed.shown()
    }
}

#[no_mangle]
pub extern "C" fn tg_pip_drags_control(pressed: OverState) -> bool {
    matches!(pressed, OverState::Playback | OverState::VolumeController)
}

#[no_mangle]
pub extern "C" fn tg_pip_release_action(
    pressed: OverState,
    over: OverState,
    dragging: bool,
) -> ReleaseAction {
    match pressed {
        OverState::Playback => ReleaseAction::Seek,
        OverState::VolumeController => ReleaseAction::Volume,
        _ if dragging || pressed == OverState::Unpressed || pressed != over => {
            ReleaseAction::Cancel
        }
        OverState::Close => ReleaseAction::Close,
        OverState::Enlarge => ReleaseAction::Enlarge,
        OverState::VolumeToggle => ReleaseAction::ToggleVolume,
        OverState::Other => ReleaseAction::TogglePlayback,
        _ => ReleaseAction::Remember,
    }
}

#[no_mangle]
pub extern "C" fn tg_pip_double_click(over: OverState, last_handled: OverState) -> bool {
    over == OverState::Other && last_handled == over
}

#[no_mangle]
pub extern "C" fn tg_pip_slider_value(offset: i32, width: i32) -> f64 {
    (f64::from(offset) / f64::from(width)).clamp(0., 1.)
}

#[no_mangle]
pub extern "C" fn tg_pip_seek_should_pause(paused: bool, finished: bool) -> bool {
    !paused && !finished
}

#[no_mangle]
pub extern "C" fn tg_pip_seek_start_paused(paused_by_seek: bool, finished: bool) -> bool {
    !paused_by_seek && !finished
}

#[no_mangle]
pub extern "C" fn tg_pip_toggled_volume(volume: f64, last_positive: f64) -> f64 {
    if volume != 0. {
        0.
    } else {
        last_positive
    }
}

#[no_mangle]
pub extern "C" fn tg_pip_playback_action(
    failed: bool,
    finished: bool,
    active: bool,
    paused: bool,
) -> PlaybackAction {
    if failed {
        PlaybackAction::Close
    } else if finished || !active {
        PlaybackAction::Restart
    } else if paused {
        PlaybackAction::Resume
    } else {
        PlaybackAction::Pause
    }
}

#[no_mangle]
pub extern "C" fn tg_pip_update_progress(
    position: i64,
    length: i64,
    unknown: i64,
    paused_by_seek: bool,
) -> bool {
    position != unknown && length != unknown && !paused_by_seek
}

#[no_mangle]
pub extern "C" fn tg_pip_playback_times(
    position: i64,
    length: i64,
    frequency: i32,
    stopped_at_end: bool,
    stopped_or_stopping: bool,
) -> PlaybackTimes {
    let position = if stopped_at_end {
        length
    } else if stopped_or_stopping {
        0
    } else {
        position
    };
    PlaybackTimes {
        duration_ms: (length * 1000) / i64::from(frequency),
        position,
    }
}

#[no_mangle]
pub extern "C" fn tg_pip_playback_seconds(
    position: i64,
    length: i64,
    frequency: i64,
) -> PlaybackSeconds {
    let elapsed = position / frequency;
    PlaybackSeconds {
        elapsed,
        remaining: (length / frequency) - elapsed,
    }
}
