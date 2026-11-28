/* Telegram Desktop Rust migration, GPL-3.0-or-later. chat_helpers/emoji_interactions.cpp,
 * pinned f799b4f. Notices: https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL */

const MIN_DELAY: i64 = 200;
const ACCUMULATE_DELAY: i64 = 1000;
const ACCEPT_SEEN_DELAY: i64 = 3000;
const MAX_DELAY: i64 = 2000;
const NEVER: i64 = i64::MAX;
const JSON_VERSION: i32 = 1;

#[no_mangle]
pub extern "C" fn tdesktop_emoji_interactions_choice_count(count: i32, has_last: bool) -> i32 {
    count - i32::from(has_last && count > 1)
}

#[no_mangle]
pub extern "C" fn tdesktop_emoji_interactions_incoming_index(
    wire_index: i32,
    count: i32,
    at: i64,
    has_last: bool,
    last_at: i64,
) -> i32 {
    if (has_last && last_at >= at) || wire_index < 1 || wire_index > count {
        -1
    } else {
        wire_index - 1
    }
}

#[no_mangle]
pub extern "C" fn tdesktop_emoji_interactions_stale(
    scheduled: i64,
    started: i64,
    now: i64,
) -> bool {
    started == 0 && scheduled + MAX_DELAY <= now
}

#[no_mangle]
pub extern "C" fn tdesktop_emoji_interactions_play_at(last_started: i64, now: i64) -> i64 {
    if last_started == 0 || last_started + MIN_DELAY <= now {
        now
    } else {
        last_started + MIN_DELAY
    }
}

#[no_mangle]
pub extern "C" fn tdesktop_emoji_interactions_expired_incoming(started: i64, now: i64) -> bool {
    started != 0 && started + MIN_DELAY <= now
}

#[no_mangle]
pub extern "C" fn tdesktop_emoji_interactions_batch_end(first_started: i64) -> i64 {
    first_started + ACCUMULATE_DELAY
}

#[no_mangle]
pub extern "C" fn tdesktop_emoji_interactions_in_batch(started: i64, end: i64) -> bool {
    started != 0 && started < end
}

#[repr(C)]
pub struct Single {
    index: i32,
    time: f64,
}

#[no_mangle]
pub extern "C" fn tdesktop_emoji_interactions_batch_entry(
    index: i32,
    started: i64,
    first_started: i64,
) -> Single {
    Single {
        index: index + 1,
        time: (started - first_started) as f64 / 1000.,
    }
}

#[no_mangle]
pub extern "C" fn tdesktop_emoji_interactions_delay(
    next: i64,
    now: i64,
    has_seen: bool,
    has_sent: bool,
) -> i64 {
    if next < NEVER {
        next - now
    } else if has_seen {
        ACCUMULATE_DELAY
    } else if has_sent {
        ACCEPT_SEEN_DELAY
    } else {
        0
    }
}

#[no_mangle]
pub extern "C" fn tdesktop_emoji_interactions_seen_delay() -> i64 {
    ACCUMULATE_DELAY
}

#[no_mangle]
pub extern "C" fn tdesktop_emoji_interactions_sent_delay() -> i64 {
    ACCEPT_SEEN_DELAY
}

#[no_mangle]
pub extern "C" fn tdesktop_emoji_interactions_seen_expired(sent: i64, now: i64) -> bool {
    sent + ACCUMULATE_DELAY <= now
}

#[no_mangle]
pub extern "C" fn tdesktop_emoji_interactions_seen_repeated(sent: i64, now: i64) -> bool {
    now - sent < ACCUMULATE_DELAY
}

#[no_mangle]
pub extern "C" fn tdesktop_emoji_interactions_sent_expired(done: i64, now: i64) -> bool {
    done != 0 && done + ACCEPT_SEEN_DELAY <= now
}

#[no_mangle]
pub extern "C" fn tdesktop_emoji_interactions_json_version() -> i32 {
    JSON_VERSION
}

#[no_mangle]
pub extern "C" fn tdesktop_emoji_interactions_valid_index(index: i32) -> bool {
    (1..=10).contains(&index)
}

#[no_mangle]
pub extern "C" fn tdesktop_emoji_interactions_valid_time(
    time: f64,
    has_last: bool,
    last: f64,
) -> bool {
    // The ordered comparisons intentionally match the Qt-converted input checks.
    !(time < 0. || time > 1. || (has_last && time <= last))
}
