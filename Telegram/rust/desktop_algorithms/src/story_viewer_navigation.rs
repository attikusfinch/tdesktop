// This file is part of Telegram Desktop.
// For license and copyright information see https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL.

const PHOTO_DURATION: i64 = 5_000;

#[repr(C)]
pub struct PhotoClock {
    started: i64,
    paused: i64,
    changed: bool,
}

#[repr(C)]
pub struct PhotoSample {
    elapsed: i64,
    duration: i64,
    finished: bool,
}

#[derive(PartialEq, Eq)]
#[repr(i32)]
pub enum JumpTarget {
    PreviousPeer,
    Story,
    NextPeer,
}

#[repr(C)]
pub struct WaitingDelta {
    delta: i32,
    changed: bool,
}

#[repr(C)]
pub struct PreloadOrder {
    indices: [i32; 3],
    count: i32,
}

#[unsafe(no_mangle)]
pub extern "C" fn tdesktop_story_viewer_photo_clock(
    started: i64,
    paused: i64,
    now: i64,
    pause: bool,
) -> PhotoClock {
    if pause {
        let changed = now - started < PHOTO_DURATION;
        PhotoClock {
            started,
            paused: if changed { now } else { paused },
            changed,
        }
    } else {
        PhotoClock {
            started: started + (now - paused),
            paused: 0,
            changed: true,
        }
    }
}

#[unsafe(no_mangle)]
pub extern "C" fn tdesktop_story_viewer_photo_sample(started: i64, now: i64) -> PhotoSample {
    let elapsed = now - started;
    PhotoSample {
        elapsed,
        duration: PHOTO_DURATION,
        finished: elapsed >= PHOTO_DURATION,
    }
}

#[unsafe(no_mangle)]
pub extern "C" fn tdesktop_story_viewer_read_threshold(
    position: i64,
    length: i64,
    frequency: i32,
    ended: bool,
    stopped_or_stopping: bool,
) -> bool {
    let position = if ended {
        length
    } else if stopped_or_stopping {
        0
    } else {
        position
    } as f64;
    position > f64::from(frequency) * 0.2 && position > 0.0
}

#[unsafe(no_mangle)]
pub extern "C" fn tdesktop_story_viewer_jump_target(index: i32, count: i32) -> JumpTarget {
    if index < 0 {
        JumpTarget::PreviousPeer
    } else if index >= count {
        JumpTarget::NextPeer
    } else {
        JumpTarget::Story
    }
}

#[unsafe(no_mangle)]
pub extern "C" fn tdesktop_story_viewer_peer_read(index: i32, count: i32) -> bool {
    index + 1 >= count
}

#[unsafe(no_mangle)]
pub extern "C" fn tdesktop_story_viewer_waiting_delta(
    index: i32,
    target: i32,
    waiting: i32,
) -> WaitingDelta {
    let delta = target - index;
    WaitingDelta {
        delta,
        changed: delta != waiting,
    }
}

#[unsafe(no_mangle)]
pub extern "C" fn tdesktop_story_viewer_album_load_more(remaining: i32) -> bool {
    remaining < 5
}

#[unsafe(no_mangle)]
pub extern "C" fn tdesktop_story_viewer_peers_load_more(remaining: i32) -> bool {
    remaining < 3
}

#[unsafe(no_mangle)]
pub extern "C" fn tdesktop_story_viewer_preload_order(index: i32, count: i32) -> PreloadOrder {
    let mut result = PreloadOrder {
        indices: [0; 3],
        count: 0,
    };
    // The exclusive upper bound in the viewer allows two forward slots.
    let next = (count - index - 1).clamp(0, 2);
    for offset in 0..next {
        result.indices[offset as usize] = index + 1 + offset;
    }
    result.count = next;
    if index > 0 {
        result.indices[next as usize] = index - 1;
        result.count += 1;
    }
    result
}
