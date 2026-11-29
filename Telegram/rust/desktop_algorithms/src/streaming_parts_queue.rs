/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/

use std::cmp::Reverse;
use std::collections::{BTreeMap, BTreeSet};
use std::ffi::c_void;

#[derive(Clone, Default)]
pub struct TgStreamingPartsQueue {
    priority: i32,
    by_offset: BTreeMap<i64, i32>,
    ordered: BTreeSet<(Reverse<i32>, i64)>,
}

#[no_mangle]
pub extern "C" fn tg_streaming_queue_new() -> *mut TgStreamingPartsQueue {
    Box::into_raw(Box::default())
}

#[no_mangle]
pub unsafe extern "C" fn tg_streaming_queue_clone(
    queue: *const TgStreamingPartsQueue,
) -> *mut TgStreamingPartsQueue {
    Box::into_raw(Box::new(
        unsafe { queue.as_ref() }.cloned().unwrap_or_default(),
    ))
}

#[no_mangle]
pub unsafe extern "C" fn tg_streaming_queue_free(queue: *mut TgStreamingPartsQueue) {
    drop(unsafe { Box::from_raw(queue) });
}

#[no_mangle]
pub extern "C" fn tg_streaming_queue_add(queue: &mut TgStreamingPartsQueue, value: i64) -> bool {
    if let Some(previous) = queue.by_offset.insert(value, queue.priority) {
        if previous == queue.priority {
            return false;
        }
        queue.ordered.remove(&(Reverse(previous), value));
    }
    queue.ordered.insert((Reverse(queue.priority), value));
    true
}

#[no_mangle]
pub extern "C" fn tg_streaming_queue_remove(queue: &mut TgStreamingPartsQueue, value: i64) -> bool {
    let Some(priority) = queue.by_offset.remove(&value) else {
        return false;
    };
    queue.ordered.remove(&(Reverse(priority), value));
    true
}

#[no_mangle]
pub extern "C" fn tg_streaming_queue_empty(queue: &TgStreamingPartsQueue) -> bool {
    queue.ordered.is_empty()
}

#[no_mangle]
pub extern "C" fn tg_streaming_queue_front(queue: &TgStreamingPartsQueue, value: &mut i64) -> bool {
    let Some(&(_, first)) = queue.ordered.first() else {
        return false;
    };
    *value = first;
    true
}

#[no_mangle]
pub extern "C" fn tg_streaming_queue_take(
    queue: &mut TgStreamingPartsQueue,
    value: &mut i64,
) -> bool {
    let Some((_, first)) = queue.ordered.pop_first() else {
        return false;
    };
    queue.by_offset.remove(&first);
    *value = first;
    true
}

#[no_mangle]
pub extern "C" fn tg_streaming_queue_clear(queue: &mut TgStreamingPartsQueue) {
    queue.by_offset.clear();
    queue.ordered.clear();
}

#[no_mangle]
pub extern "C" fn tg_streaming_queue_reset_priorities(queue: &mut TgStreamingPartsQueue) {
    queue.priority = queue.priority.wrapping_add(1);
}

#[no_mangle]
pub unsafe extern "C" fn tg_streaming_queue_take_range(
    queue: *mut TgStreamingPartsQueue,
    from: i64,
    till: i64,
    context: *mut c_void,
    emit: extern "C" fn(*mut c_void, i64),
) {
    if from >= till {
        return;
    }
    let queue = unsafe { &mut *queue };
    let values: Vec<_> = queue
        .by_offset
        .range(from..till)
        .map(|(&value, _)| value)
        .collect();
    for &value in &values {
        tg_streaming_queue_remove(queue, value);
    }
    for value in values {
        emit(context, value);
    }
}

#[no_mangle]
pub extern "C" fn tg_streaming_part_valid(
    offset: i64,
    length: i64,
    size: i64,
    part_size: i64,
    failed_offset: i64,
) -> bool {
    offset != failed_offset && (length == part_size || offset.checked_add(length) == Some(size))
}

struct RequestSample {
    start: i64,
    end: i64,
    offset: i64,
}

#[derive(Default)]
pub struct TgStreamingRequestStats {
    first_request_start: i64,
    samples: Vec<RequestSample>,
}

#[no_mangle]
pub extern "C" fn tg_streaming_stats_new() -> *mut TgStreamingRequestStats {
    Box::into_raw(Box::default())
}

#[no_mangle]
pub unsafe extern "C" fn tg_streaming_stats_free(stats: *mut TgStreamingRequestStats) {
    drop(unsafe { Box::from_raw(stats) });
}

#[no_mangle]
pub extern "C" fn tg_streaming_stats_start(
    stats: &mut TgStreamingRequestStats,
    offset: i64,
    first_time: i64,
    start: i64,
) {
    if stats.first_request_start == 0 {
        stats.first_request_start = first_time;
    }
    stats.samples.push(RequestSample {
        start,
        end: 0,
        offset,
    });
}

#[no_mangle]
pub extern "C" fn tg_streaming_stats_finish(
    stats: &mut TgStreamingRequestStats,
    offset: i64,
    time: i64,
) -> bool {
    // The first eligible sample also wins when an offset has been requested again.
    let Some(sample) = stats
        .samples
        .iter_mut()
        .find(|sample| sample.offset == offset && sample.start < time)
    else {
        return false;
    };
    sample.end = time;
    true
}

#[no_mangle]
pub extern "C" fn tg_streaming_stats_check_delay(
    stats: &TgStreamingRequestStats,
    time: i64,
    interval: i64,
    window: i64,
) -> i64 {
    (time + interval).max(stats.first_request_start + window) - time
}

#[no_mangle]
pub extern "C" fn tg_streaming_stats_estimate(
    stats: &mut TgStreamingRequestStats,
    time: i64,
    window: i64,
    part_size: i64,
    bytes_per_second: &mut i32,
    unreliable: &mut bool,
) -> bool {
    let from = time - window;
    let mut recent = false;
    stats.samples.retain(|sample| {
        recent |= sample.start >= from;
        recent || sample.end == 0 || sample.end >= from
    });
    let Some(first) = stats.samples.first() else {
        return false;
    };

    let mut counted_till = first.start;
    let mut duration = 0;
    let mut received = 0;
    for sample in &stats.samples {
        counted_till = counted_till.max(sample.start);
        let till = if sample.end == 0 { time } else { sample.end };
        if till > counted_till {
            duration += till - counted_till;
            counted_till = till;
        }
        if sample.end != 0 {
            received += part_size;
        }
    }
    if duration == 0 {
        return false;
    }
    *bytes_per_second = (received * 1000 / duration).clamp(0, 64 * 1024 * 1024) as i32;
    *unreliable = received < 3 * part_size;
    true
}
