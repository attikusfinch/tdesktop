/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/

const WAITING_FOR_DIMENSIONS: i32 = -3;
const WAITING_FOR_REQUEST: i32 = -2;
const WAITING_FOR_FIRST_FRAME: i32 = -1;
const NO_SLOT: i32 = -1;
const GIF_PAUSE_DELAY_MS: i64 = 200;
const IDLE_WAKE_DELAY_MS: i64 = 86_400_000;

#[repr(i32)]
pub enum RingAction {
    ShowSlot,
    WriteSlot,
    NextWriteSlot,
    IdleNextWriteSlot,
    AdvanceShow,
    AdvanceWrite,
}

// Each operation uses the step acquired by its C++ caller. NO_SLOT applies
// to slot selection. A transition without a publication returns the input step.
#[no_mangle]
pub extern "C" fn tg_clip_reader_ring(step: i32, action: RingAction) -> i32 {
    match action {
        RingAction::ShowSlot => match step {
            WAITING_FOR_DIMENSIONS => NO_SLOT,
            WAITING_FOR_REQUEST | WAITING_FOR_FIRST_FRAME => 0,
            _ => (step / 2) % 3,
        },
        RingAction::WriteSlot => match step {
            WAITING_FOR_REQUEST => NO_SLOT,
            WAITING_FOR_DIMENSIONS | WAITING_FOR_FIRST_FRAME => 0,
            _ => ((step + 2) / 2) % 3,
        },
        RingAction::NextWriteSlot | RingAction::IdleNextWriteSlot => {
            if step < WAITING_FOR_FIRST_FRAME
                || (matches!(action, RingAction::IdleNextWriteSlot) && step % 2 != 0)
            {
                NO_SLOT
            } else {
                ((step + 4) / 2) % 3
            }
        }
        RingAction::AdvanceShow => match step {
            WAITING_FOR_REQUEST => WAITING_FOR_FIRST_FRAME,
            0 | 2 | 4 => step + 1,
            _ => step,
        },
        RingAction::AdvanceWrite => match step {
            WAITING_FOR_DIMENSIONS => WAITING_FOR_REQUEST,
            WAITING_FOR_FIRST_FRAME => 0,
            1 | 3 | 5 => (step + 1) % 6,
            _ => step,
        },
    }
}

#[no_mangle]
pub extern "C" fn tg_clip_reader_reprepare(
    prepared_width: i32,
    prepared_height: i32,
    requested_width: i32,
    requested_height: i32,
    same_color: bool,
) -> bool {
    (prepared_width, prepared_height) != (requested_width, requested_height) || !same_color
}

#[no_mangle]
pub extern "C" fn tg_clip_reader_repaint(
    auto_paused_gif: bool,
    video_paused_at: i64,
    now: i64,
    next_frame_when: i64,
) -> bool {
    !auto_paused_gif && video_paused_at == 0 && now >= next_frame_when
}

#[repr(i32)]
pub enum GifPauseAction {
    KeepPlaying,
    Pause,
    CheckPrevious,
}

#[no_mangle]
pub extern "C" fn tg_clip_reader_gif_pause(
    shown_at: i64,
    displayed: i32,
    now: i64,
) -> GifPauseAction {
    if displayed > 0 {
        GifPauseAction::KeepPlaying
    } else if shown_at.saturating_add(GIF_PAUSE_DELAY_MS) < now {
        GifPauseAction::Pause
    } else {
        GifPauseAction::CheckPrevious
    }
}

#[repr(C)]
pub struct VideoPauseUpdate {
    paused_at: i64,
    delay: i64,
}

#[no_mangle]
pub extern "C" fn tg_clip_reader_video_pause(
    requested: bool,
    now: i64,
    paused_at: i64,
) -> VideoPauseUpdate {
    if requested {
        VideoPauseUpdate {
            paused_at: if paused_at == 0 { now } else { paused_at },
            delay: 0,
        }
    } else {
        VideoPauseUpdate {
            paused_at: 0,
            delay: if paused_at == 0 {
                0
            } else {
                now.wrapping_sub(paused_at)
            },
        }
    }
}

#[no_mangle]
pub extern "C" fn tg_clip_reader_wake_at(
    video_paused_at: i64,
    started: bool,
    next_frame_when: i64,
    now: i64,
) -> i64 {
    if video_paused_at == 0 && started && next_frame_when != 0 {
        next_frame_when
    } else {
        now.wrapping_add(IDLE_WAKE_DELAY_MS)
    }
}
