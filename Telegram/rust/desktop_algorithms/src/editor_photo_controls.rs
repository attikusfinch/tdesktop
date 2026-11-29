/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
use crate::editor_audio_timeline::tdesktop_editor_audio_timeline_child_width;

const TRANSFORM: i32 = 0;
const PAINT: i32 = 1;
const OUT: i32 = 2;

#[repr(C)]
pub struct ShortestFrames {
    from: i32,
    to: i32,
}

#[no_mangle]
pub extern "C" fn tdesktop_editor_photo_controls_shortest_frames(
    active: bool,
    frame_count: i32,
) -> ShortestFrames {
    let last = frame_count - 1;
    if active {
        ShortestFrames { from: 0, to: last }
    } else {
        ShortestFrames { from: last, to: 0 }
    }
}

#[repr(u8)]
pub enum BarStep {
    ShowTarget,
    MoveCurrent,
    SwapBars,
}

#[repr(C)]
pub struct TimelineLayout {
    width: i32,
    left: i32,
    shortest_left: i32,
}

#[no_mangle]
pub extern "C" fn tdesktop_editor_photo_controls_mode_shows_bar(mode: i32) -> bool {
    mode != OUT
}

#[no_mangle]
pub extern "C" fn tdesktop_editor_photo_controls_transform_bar(mode: i32) -> bool {
    mode == TRANSFORM
}

#[no_mangle]
pub extern "C" fn tdesktop_editor_photo_controls_history_mode(mode: i32) -> bool {
    mode == PAINT
}

#[no_mangle]
pub extern "C" fn tdesktop_editor_photo_controls_animate_bar(
    paint_visible: bool,
    transform_visible: bool,
) -> bool {
    paint_visible != transform_visible
}

#[no_mangle]
pub extern "C" fn tdesktop_editor_photo_controls_bar_step(
    same_bar: bool,
    progress: f64,
) -> BarStep {
    if same_bar {
        BarStep::ShowTarget
    } else if progress == 1.0 {
        BarStep::SwapBars
    } else {
        BarStep::MoveCurrent
    }
}

#[no_mangle]
pub extern "C" fn tdesktop_editor_photo_controls_legend_fits(
    bar_left: i32,
    legend_left: i32,
    legend_width: i32,
) -> bool {
    i64::from(bar_left) >= i64::from(legend_left) + i64::from(legend_width)
}

#[no_mangle]
pub extern "C" fn tdesktop_editor_photo_controls_timeline_shown(
    video_shown: bool,
    audio_shown: bool,
) -> bool {
    video_shown || audio_shown
}

#[no_mangle]
pub extern "C" fn tdesktop_editor_photo_controls_timeline_layout(
    bar_left: i32,
    bar_width: i32,
    skip: i32,
    undo_width: i32,
    shortest_shown: bool,
    shortest_width: i32,
    redo_width: i32,
) -> TimelineLayout {
    let left = undo_width + skip;
    let shortest = if shortest_shown {
        shortest_width + skip
    } else {
        0
    };
    let width =
        tdesktop_editor_audio_timeline_child_width(bar_width - left - shortest - redo_width - skip);
    let left = bar_left + left;
    TimelineLayout {
        width,
        left,
        shortest_left: left + width + skip,
    }
}

#[no_mangle]
pub extern "C" fn tdesktop_editor_photo_controls_mask_rect(width: i32, height: i32) -> bool {
    width > 0 && height > 0
}

#[no_mangle]
pub extern "C" fn tdesktop_editor_photo_controls_accept_action_key(animating: bool) -> bool {
    !animating
}

#[no_mangle]
pub extern "C" fn tdesktop_editor_photo_controls_toggle_legend(auto_repeat: bool) -> bool {
    !auto_repeat
}
