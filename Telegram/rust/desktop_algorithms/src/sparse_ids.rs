// This file is part of Telegram Desktop.
// https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
//
// Count and query rules adapted from storage_sparse_ids_list.rs in the
// earlier Telegram Rust migration. The native flat sets supply ranks and
// retain ownership of the message IDs and update events.

const ABSENT: i64 = i64::MIN;

#[repr(C)]
pub struct AddCount {
    count: i64,
    complete: u32,
}

#[repr(C)]
pub struct Window {
    skipped_before: i64,
    skipped_after: i64,
    first: i32,
    end: i32,
}

#[no_mangle]
pub extern "C" fn tdesktop_sparse_ids_add_count(
    current: i64,
    supplied: i64,
    increment: i32,
    slice_size: i64,
    slice_full: u32,
    updated_size: i64,
) -> AddCount {
    let mut count = if supplied != ABSENT {
        supplied
    } else if current != ABSENT && increment > 0 {
        (current + i64::from(increment)).min(i64::from(i32::MAX))
    } else {
        current
    };
    // Negative server counts never satisfy the native unsigned size comparison.
    let complete = slice_size >= 0 && count >= 0 && slice_size >= count;
    if slice_size >= 0 && (complete || slice_full != 0) {
        count = slice_size;
    }
    if count != ABSENT && updated_size >= 0 {
        count = count.max(updated_size);
    }
    AddCount {
        count,
        complete: u32::from(complete),
    }
}

#[no_mangle]
pub extern "C" fn tdesktop_sparse_ids_remove_count(current: i64, decrement: u32) -> i64 {
    current - i64::from(current > 0 && decrement != 0)
}

#[no_mangle]
pub extern "C" fn tdesktop_sparse_ids_count_after(
    range_from: i64,
    till_id: i64,
    suffix_size: i64,
    limit: i32,
    bottom_known: u32,
) -> u32 {
    u32::from(
        bottom_known != 0
            && (range_from == 0 || range_from <= till_id)
            && suffix_size <= i64::from(limit),
    )
}

#[no_mangle]
pub extern "C" fn tdesktop_sparse_ids_window(
    have_before: i32,
    have_after: i32,
    limit_before: i32,
    limit_after: i32,
    top_known: u32,
    bottom_known: u32,
    count: i64,
) -> Window {
    let have_before = i64::from(have_before);
    let have_after = i64::from(have_after);
    let before = have_before.min(i64::from(limit_before));
    let after = have_after.min(i64::from(limit_after) + 1);
    let first = have_before - before;
    let end = have_before + after;
    if first < 0 || end < first || end > have_before + have_after || end > i64::from(i32::MAX) {
        return Window {
            skipped_before: ABSENT,
            skipped_after: ABSENT,
            first: -1,
            end: -1,
        };
    }

    let mut skipped_before = (top_known != 0).then_some(first);
    let mut skipped_after = (bottom_known != 0).then_some(have_after - after);
    let len = end - first;
    if count != ABSENT {
        match (skipped_before, skipped_after) {
            (None, Some(skipped)) => skipped_before = Some(count - skipped - len),
            (Some(skipped), None) => skipped_after = Some(count - skipped - len),
            _ => {}
        }
    }
    Window {
        skipped_before: skipped_before.unwrap_or(ABSENT),
        skipped_after: skipped_after.unwrap_or(ABSENT),
        first: first as i32,
        end: end as i32,
    }
}
