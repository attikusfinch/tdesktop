/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
const NO_TIMESTAMP: i64 = i64::MIN;

#[repr(i32)]
pub enum Action {
    Keep,
    Skip,
    Stop,
}

#[repr(C)]
pub struct State {
    first_pts: i64,
    first_dts: i64,
    last_pts: i64,
    last_dts: i64,
    duration_pts: i64,
}

#[repr(C)]
pub struct Packet {
    pts: i64,
    dts: i64,
    action: Action,
}

fn position(pts: i64, dts: i64) -> i64 {
    if pts != NO_TIMESTAMP {
        pts
    } else {
        dts
    }
}

fn rebase(timestamp: i64, first: &mut i64, last: &mut i64) -> i64 {
    if timestamp == NO_TIMESTAMP {
        return timestamp;
    }
    if *first == NO_TIMESTAMP {
        *first = timestamp;
    }
    // Wrapping only affects inputs that overflowed signed arithmetic in C++.
    let mut timestamp = timestamp.wrapping_sub(*first).max(0);
    if timestamp <= *last {
        timestamp = last.wrapping_add(1);
    }
    *last = timestamp;
    timestamp
}

#[no_mangle]
pub extern "C" fn tdesktop_audio_trim_valid_range(from: i64, till: i64) -> bool {
    from >= 0 && till > from
}

// C++ supplies a live, exclusively borrowed stack state for each packet.
#[no_mangle]
pub extern "C" fn tdesktop_audio_trim_packet(
    state: &mut State,
    from: i64,
    till: i64,
    pts: i64,
    dts: i64,
    duration: i64,
) -> Packet {
    let start = position(pts, dts);
    let duration = duration.max(0);
    if start != NO_TIMESTAMP {
        let end = start.wrapping_add(duration);
        if start >= till {
            return Packet {
                pts,
                dts,
                action: Action::Stop,
            };
        }
        if end != NO_TIMESTAMP && end <= from {
            return Packet {
                pts,
                dts,
                action: Action::Skip,
            };
        }
    }

    let pts = rebase(pts, &mut state.first_pts, &mut state.last_pts);
    let dts = rebase(dts, &mut state.first_dts, &mut state.last_dts);
    let position = position(pts, dts);
    if position != NO_TIMESTAMP {
        state.duration_pts = state.duration_pts.max(position.wrapping_add(duration));
    }
    Packet {
        pts,
        dts,
        action: Action::Keep,
    }
}
