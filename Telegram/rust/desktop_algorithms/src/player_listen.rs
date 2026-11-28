// This file is part of Telegram Desktop. For license and copyright information:
// https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL

#[repr(C)]
pub struct ListenAccounting {
    listened_ms: i64,
    play_started_at: i64,
    playing: i64,
}

#[repr(u8)]
pub enum ListenEvent {
    Replace,
    Play,
    Pause,
    Stop,
    Finalize,
}

#[repr(u8)]
pub enum ListenAction {
    None,
    CancelTimer,
    ArmTimer,
    Report,
    CancelTimerAndReport,
}

#[no_mangle]
pub unsafe extern "C" fn tdesktop_player_listen_update(
    accounting: *mut ListenAccounting,
    event: ListenEvent,
    now: extern "C" fn() -> i64,
) -> ListenAction {
    use ListenAction::*;
    use ListenEvent::*;

    if matches!(event, Replace) {
        (*accounting).listened_ms = 0;
        (*accounting).playing = 0;
        return CancelTimer;
    }

    let was_playing = (*accounting).playing != 0;
    let playing = matches!(event, Play);
    if was_playing == playing {
        return if matches!(event, Finalize) {
            CancelTimerAndReport
        } else {
            None
        };
    }

    (*accounting).playing = i64::from(playing);
    let current_time = now();
    if playing {
        (*accounting).play_started_at = current_time;
        return CancelTimer;
    }

    (*accounting).listened_ms += current_time - (*accounting).play_started_at;
    match event {
        Stop => Report,
        Finalize => CancelTimerAndReport,
        _ => ArmTimer,
    }
}

#[no_mangle]
pub unsafe extern "C" fn tdesktop_player_listen_take_duration(
    accounting: *mut ListenAccounting,
    has_document: u8,
) -> i32 {
    let duration = (std::mem::take(&mut (*accounting).listened_ms) / 1000) as i32;
    if has_document != 0 && duration >= 3 {
        duration
    } else {
        0
    }
}
