/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#[repr(i32)]
pub enum BatchAction {
    Ignore,
    End,
    Decode,
}

#[repr(i32)]
pub enum FrameAction {
    Fail,
    Wait,
    UseSkipped,
    Start,
    Skip,
}

#[repr(i32)]
pub enum MixerAction {
    Ignore,
    Finish,
    Fail,
    Publish,
}

#[no_mangle]
pub extern "C" fn tg_streaming_audio_batch(count: usize, first_empty: bool) -> BatchAction {
    if count == 0 {
        BatchAction::Ignore
    } else if first_empty {
        BatchAction::End
    } else {
        BatchAction::Decode
    }
}

#[no_mangle]
pub extern "C" fn tg_streaming_audio_frame(
    error: i32,
    eof: i32,
    again: i32,
    read_till_end: bool,
    has_skipped: bool,
    position: i64,
    unknown: i64,
    requested: i64,
) -> FrameAction {
    use FrameAction::*;
    if error == eof {
        if has_skipped {
            UseSkipped
        } else {
            Fail
        }
    } else if error < 0 {
        if error == again && !read_till_end {
            Wait
        } else {
            Fail
        }
    } else if position == unknown {
        Fail
    } else if position >= requested {
        Start
    } else {
        Skip
    }
}

#[no_mangle]
pub extern "C" fn tg_streaming_audio_received(
    read_till_end: bool,
    duration: i64,
    started: i64,
) -> i64 {
    if read_till_end {
        duration
    } else {
        started
    }
}

#[no_mangle]
pub extern "C" fn tg_streaming_audio_mixer_update(state: i32) -> MixerAction {
    // Media::Player::State values are checked at the C++ call site.
    match state {
        0x01 | 0x02 | 0x30 => MixerAction::Finish,
        0x03 | 0x04 => MixerAction::Fail,
        0x08 | 0x10 | 0x18 | 0x20 | 0x38 => MixerAction::Publish,
        _ => MixerAction::Ignore,
    }
}

#[no_mangle]
pub extern "C" fn tg_streaming_audio_position(samples: i64, frequency: i32, duration: i64) -> i64 {
    let frequency = i128::from(frequency);
    let rounded = (i128::from(samples) * 1000 + frequency / 2) / frequency;
    rounded.clamp(0, i128::from(duration - 1)) as i64
}
