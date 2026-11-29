// Private ABI shared with media_view_playback_sponsored_rust.h.
const MIN_DELAY: i64 = 1000;
const MIN_EXTRA_DURATION: i64 = 5000;

#[repr(i32)]
pub enum Action {
    Close,
    PromotePremium,
    Pause,
    Unpause,
}

#[repr(i32)]
pub enum UpdateAction {
    Start,
    FinishStart,
    Hide,
    Finish,
    Restore,
    Wait,
}

#[repr(C)]
pub struct Update {
    delay: i64,
    action: UpdateAction,
}

#[repr(C)]
pub struct Countdown {
    seconds_till: i64,
    allow_close_left: f64,
    allowed_progress: f64,
    allow_close: bool,
}

#[no_mangle]
pub extern "C" fn tg_playback_sponsored_reset(
    initial: bool,
    index: usize,
    count: usize,
    left: i64,
) -> bool {
    initial || index > count || (index == count && left <= 0)
}

#[no_mangle]
pub extern "C" fn tg_playback_sponsored_delay(delay: i64) -> i64 {
    delay.max(MIN_DELAY)
}

#[no_mangle]
pub extern "C" fn tg_playback_sponsored_remaining(left: i64, now: i64, start: i64) -> i64 {
    left - (now - start)
}

#[no_mangle]
pub extern "C" fn tg_playback_sponsored_update(
    previous: i64,
    left: i64,
    has_message: bool,
    duration_min: i64,
    duration_max: i64,
) -> Update {
    let duration = if has_message {
        (duration_min + MIN_EXTRA_DURATION).max(duration_max)
    } else {
        0
    };

    let (action, delay) = if previous > 0 && left <= 0 {
        if duration != 0 {
            (UpdateAction::Start, duration)
        } else {
            (UpdateAction::FinishStart, 0)
        }
    } else if previous <= 0 && left <= -duration {
        if duration != 0 {
            (UpdateAction::Hide, 0)
        } else {
            (UpdateAction::Finish, 0)
        }
    } else if left > 0 {
        (UpdateAction::Wait, left)
    } else if duration != 0 {
        (UpdateAction::Restore, left + duration)
    } else {
        (UpdateAction::Wait, left)
    };
    Update { delay, action }
}

fn seconds_rounded_up(ms: i64) -> i64 {
    (ms.max(0) + 999) / 1000
}

#[no_mangle]
pub extern "C" fn tg_playback_sponsored_countdown(
    now: i64,
    paused_at: i64,
    started_at: i64,
    allow_close_at: i64,
    allow_close: bool,
    animations_disabled: bool,
    fade_duration: i64,
) -> Countdown {
    let paused = paused_at != 0;
    let ms_till = allow_close_at - if paused { paused_at } else { now };
    let ms_full = allow_close_at - started_at;
    let seconds_till = seconds_rounded_up(ms_till);
    let seconds_full = seconds_rounded_up(ms_full);
    let allow_close_left = if animations_disabled {
        if seconds_full != 0 {
            seconds_till as f64 / seconds_full as f64
        } else {
            0.0
        }
    } else if ms_full != 0 {
        let fraction = ms_till as f64 / ms_full as f64;
        // Match std::max(fraction, 0.), including negative zero.
        if fraction < 0.0 {
            0.0
        } else {
            fraction
        }
    } else {
        0.0
    };
    let allowed_progress = if animations_disabled {
        if seconds_till != 0 {
            0.0
        } else {
            1.0
        }
    } else {
        (-ms_till).clamp(0, fade_duration) as f64 / fade_duration as f64
    };

    Countdown {
        seconds_till,
        allow_close_left,
        allowed_progress,
        allow_close: if paused {
            allow_close
        } else {
            now >= allow_close_at
        },
    }
}

#[no_mangle]
pub extern "C" fn tg_playback_sponsored_close_click(allow_close: bool) -> Action {
    if allow_close {
        Action::Close
    } else {
        Action::PromotePremium
    }
}

#[no_mangle]
pub extern "C" fn tg_playback_sponsored_link_click(pressed: bool, over: bool) -> bool {
    pressed && over
}
