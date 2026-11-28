/* Telegram Desktop Rust migration, GPL-3.0-or-later. history/view/history_view_emoji_interactions.cpp,
 * pinned f799b4f. Notices: https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL */

use std::ffi::c_int;

const MAX_PLAYS: usize = 5;
const HALF_PLAYED_THRESHOLD: usize = 3;
const MIN_DELAY_MS: i64 = 200;
const DROP_DELAY_MS: i64 = 2000;

#[no_mangle]
pub extern "C" fn tdesktop_history_emoji_scan_delayed(has_delayed: bool, plays: usize) -> bool {
    has_delayed && plays < MAX_PLAYS
}

#[repr(u8)]
pub enum FrameDelay {
    TooEarly,
    Ready,
    PastHalf,
}

#[no_mangle]
pub extern "C" fn tdesktop_history_emoji_frame_delay(
    frame: c_int,
    count: c_int,
    rate: c_int,
) -> FrameDelay {
    if count == 0
        || rate == 0
        || frame == 0
        || i64::from(frame) * 1000 < MIN_DELAY_MS * i64::from(rate)
    {
        FrameDelay::TooEarly
    } else if i64::from(frame) * 2 > i64::from(count) {
        FrameDelay::PastHalf
    } else {
        FrameDelay::Ready
    }
}

#[no_mangle]
pub extern "C" fn tdesktop_history_emoji_start_delayed(plays: usize, half_played: bool) -> bool {
    plays < HALF_PLAYED_THRESHOLD || half_played
}

#[no_mangle]
pub extern "C" fn tdesktop_history_emoji_delayed_live(at: i64, now: i64) -> bool {
    i128::from(at) + i128::from(DROP_DELAY_MS) > i128::from(now)
}

#[no_mangle]
pub extern "C" fn tdesktop_history_emoji_visible(
    top: c_int,
    bottom: c_int,
    visible_top: c_int,
    visible_bottom: c_int,
) -> bool {
    visible_top < bottom && visible_bottom > top && visible_top != visible_bottom
}

#[no_mangle]
pub extern "C" fn tdesktop_history_emoji_loop_finished(started: bool, frame: c_int) -> bool {
    started && frame == 0
}

#[repr(u8)]
pub enum PremiumAction {
    Start,
    Skip,
    Erase,
    Rebind,
}

#[no_mangle]
pub extern "C" fn tdesktop_history_emoji_premium_action(
    already: bool,
    replacing: bool,
    found: bool,
) -> PremiumAction {
    match (already, replacing, found) {
        (true, true, true) => PremiumAction::Erase,
        (false, true, true) => PremiumAction::Rebind,
        (true, false, _) => PremiumAction::Skip,
        _ => PremiumAction::Start,
    }
}

#[repr(u8)]
pub enum PendingAction {
    Remove,
    Play,
    WaitForList,
    WaitForDownload,
}

#[no_mangle]
pub extern "C" fn tdesktop_history_emoji_pending_action(
    resolved: bool,
    has_effect: bool,
    has_document: bool,
) -> PendingAction {
    if resolved {
        PendingAction::Play
    } else if !has_effect {
        PendingAction::Remove
    } else if has_document {
        PendingAction::WaitForDownload
    } else {
        PendingAction::WaitForList
    }
}

#[repr(C)]
pub struct Point {
    x: c_int,
    y: c_int,
}

#[no_mangle]
pub extern "C" fn tdesktop_history_emoji_rect_origin(
    view_top: c_int,
    anchor: Point,
    anchor_width: c_int,
    anchor_height: c_int,
    width: c_int,
    height: c_int,
    right: bool,
    premium: bool,
    message: bool,
    sticker_width: c_int,
    sticker_height: c_int,
) -> Point {
    if message {
        let shift = if right { -width / 3 } else { width / 3 };
        Point {
            x: shift + anchor.x + (anchor_width - width) / 2,
            y: view_top + anchor.y + (anchor_height - height) / 2,
        }
    } else {
        let shift = if premium {
            (f64::from(sticker_width) * (21.0 / 240.0)) as c_int
        } else {
            width / 40
        };
        Point {
            x: if right {
                anchor.x + anchor_width + shift - width
            } else {
                anchor.x - shift
            },
            y: view_top + anchor.y + (sticker_height - height) / 2,
        }
    }
}
