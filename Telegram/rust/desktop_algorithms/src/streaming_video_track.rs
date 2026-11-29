/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/

const UNKNOWN: i64 = i64::MIN;
const FINISHED: i64 = i64::MAX;

#[repr(C)]
#[derive(Clone, Copy)]
pub struct FrameTiming {
    position: i64,
    displayed: i64,
}

impl FrameTiming {
    fn decoded(self) -> bool {
        self.position != UNKNOWN && self.displayed == UNKNOWN
    }
}

#[repr(i32)]
pub enum PrepareAction {
    ReadFirst,
    ReadSecond,
    SwapAndReadSecond,
    SkipSecond,
    Present,
    Wait,
    SwapAndWait,
    InvalidDelay,
}

type Round = extern "C" fn(f64) -> f64;

fn world_delay(delay: i64, speed: f64, round: Round) -> i64 {
    if delay <= 0 || speed <= 0.0 || speed == 1.0 {
        delay
    } else {
        (round(delay as f64 / speed) as i64).max(1)
    }
}

#[no_mangle]
pub extern "C" fn tg_streaming_video_prepare(
    mut first: FrameTiming,
    mut second: FrameTiming,
    awaiting_shown: bool,
    drop_stale: bool,
    track_time: i64,
    speed: f64,
    round: Round,
    delay: &mut i64,
) -> PrepareAction {
    use PrepareAction::*;
    if !first.decoded() {
        return ReadFirst;
    }
    if !second.decoded() {
        return ReadSecond;
    }

    let swap = second.position < first.position;
    if swap {
        std::mem::swap(&mut first, &mut second);
    }
    if !awaiting_shown {
        *delay = UNKNOWN;
        return if swap { SwapAndWait } else { Present };
    }
    if second.position == FINISHED || !drop_stale {
        *delay = UNKNOWN;
    } else if first.position < track_time {
        // After sorting, move the older frame into the second slot for reuse.
        return if swap { SkipSecond } else { SwapAndReadSecond };
    } else {
        let Some(track_delay) = first
            .position
            .checked_sub(track_time)
            .and_then(|d| d.checked_add(1))
        else {
            return InvalidDelay;
        };
        *delay = world_delay(track_delay, speed, round);
    }
    if swap {
        SwapAndWait
    } else {
        Wait
    }
}

#[no_mangle]
pub extern "C" fn tg_streaming_video_pending_check(
    first: FrameTiming,
    second: FrameTiming,
    drop_stale: bool,
    track_time: i64,
    speed: f64,
    round: Round,
) -> i64 {
    if !first.decoded() || !second.decoded() {
        0
    } else if second.position == FINISHED || !drop_stale || first.position < track_time {
        UNKNOWN
    } else {
        world_delay(first.position - track_time + 1, speed, round)
    }
}

#[no_mangle]
pub extern "C" fn tg_streaming_video_display_deadline(
    position: i64,
    track_time: i64,
    world_time: i64,
    added_delay: i64,
    speed: f64,
    round: Round,
) -> i64 {
    world_time + added_delay + (round((position - track_time) as f64 / speed) as i64)
}

#[repr(i32)]
pub enum MainAction {
    Check,
    Display,
    Show,
}

#[no_mangle]
pub extern "C" fn tg_streaming_video_main_transition(
    action: MainAction,
    displayed: i64,
    time: i64,
    shown_phase: i32,
) -> i64 {
    match action {
        MainAction::Check if displayed != UNKNOWN => FINISHED,
        MainAction::Check => time,
        MainAction::Display if displayed == UNKNOWN => time,
        MainAction::Display => displayed,
        MainAction::Show if displayed == UNKNOWN => -1,
        MainAction::Show => i64::from(shown_phase),
    }
}
