/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
use crate::player_progress::tdesktop_player_progress_seek_position;

const CHAPTER_EPSILON: f64 = 0.005;

#[repr(i32)]
pub enum Chapter {
    Next,
    Previous,
    Current,
}

#[no_mangle]
pub extern "C" fn tdesktop_playback_controls_has_divider(position: f64) -> bool {
    position > 0.0
}

/// The caller supplies a readable array of chapter positions in caption order.
#[no_mangle]
pub unsafe extern "C" fn tdesktop_playback_controls_chapter(
    positions: *const f64,
    count: usize,
    progress: f64,
    chapter: Chapter,
) -> i32 {
    if count == 0 {
        return -1;
    }
    let positions = unsafe { std::slice::from_raw_parts(positions, count) };
    let index = match chapter {
        Chapter::Next => positions
            .iter()
            .position(|&p| p > progress + CHAPTER_EPSILON),
        Chapter::Previous => positions
            .iter()
            .rposition(|&p| p < progress - CHAPTER_EPSILON),
        Chapter::Current => positions.iter().rposition(|&p| p <= progress),
    };
    index.map_or(-1, |index| index as i32)
}

#[no_mangle]
pub extern "C" fn tdesktop_playback_controls_seek(
    progress: f64,
    duration_ms: i64,
    previous_ms: i64,
    finished: bool,
) -> i64 {
    if duration_ms == 0 {
        return -1;
    }
    let position = tdesktop_player_progress_seek_position(progress, duration_ms);
    if !finished && position == previous_ms {
        -1
    } else {
        position
    }
}

#[no_mangle]
pub extern "C" fn tdesktop_playback_controls_buffered(ready: i64, total: i64, header: i64) -> f64 {
    if ready > 0 && ready == total {
        1.0
    } else if header == 0 || ready <= header || total <= header {
        0.0
    } else {
        (ready - header) as f64 / (total - header) as f64
    }
}

#[no_mangle]
pub extern "C" fn tdesktop_playback_controls_show_download(ready: i64, total: i64) -> bool {
    ready != 0 && ready != total
}

#[no_mangle]
pub extern "C" fn tdesktop_playback_controls_download_percent(ready: i64, total: i64) -> i32 {
    let progress = if total != 0 {
        ready as f64 / total as f64
    } else {
        0.0
    };
    (progress * 100.0).round() as i32
}

#[repr(C)]
pub struct TimeText {
    already: i64,
    left: i64,
}

#[repr(C)]
pub struct PlaybackTime {
    text: TimeText,
    duration_ms: i64,
}

#[no_mangle]
pub extern "C" fn tdesktop_playback_controls_time(
    position: i64,
    length: i64,
    frequency: i32,
    stopped_at_end: bool,
    stopped_or_stopping: bool,
) -> PlaybackTime {
    let position = if stopped_at_end {
        length
    } else if stopped_or_stopping {
        0
    } else {
        position
    };
    let frequency = i64::from(frequency);
    let already = position.checked_div(frequency).unwrap_or(0);
    PlaybackTime {
        text: TimeText {
            already,
            left: length.checked_div(frequency).unwrap_or(0) - already,
        },
        duration_ms: length
            .wrapping_mul(1000)
            .checked_div(frequency)
            .unwrap_or(0),
    }
}

#[no_mangle]
pub extern "C" fn tdesktop_playback_controls_seek_time(position: i64, duration: i64) -> TimeText {
    let already = position / 1000;
    TimeText {
        already,
        left: duration / 1000 - already,
    }
}
