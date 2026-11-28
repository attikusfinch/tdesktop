use std::slice;

#[repr(C)]
pub struct OptionBytes {
    data: *const u8,
    size: usize,
}

#[repr(C)]
#[derive(Clone, Copy, PartialEq, Eq)]
pub struct Vote {
    count: i32,
    chosen: u8,
    correct: u8,
}

#[repr(C)]
pub struct ResultRow {
    option: OptionBytes,
    vote: Vote,
    has_count: u8,
}

// Callers keep all nonempty ranges valid and mutable ranges disjoint.
unsafe fn read<'a, T>(data: *const T, size: usize) -> &'a [T] {
    if size == 0 {
        &[]
    } else {
        unsafe { slice::from_raw_parts(data, size) }
    }
}

unsafe fn write<'a, T>(data: *mut T, size: usize) -> &'a mut [T] {
    if size == 0 {
        &mut []
    } else {
        unsafe { slice::from_raw_parts_mut(data, size) }
    }
}

unsafe fn first_match(options: &[OptionBytes], key: &OptionBytes) -> Option<usize> {
    let key = unsafe { read(key.data, key.size) };
    options
        .iter()
        .position(|option| unsafe { read(option.data, option.size) } == key)
}

#[no_mangle]
pub unsafe extern "C" fn td_poll_preserve_votes(
    old_options: *const OptionBytes,
    old_votes: *const Vote,
    old_size: usize,
    options: *const OptionBytes,
    votes: *mut Vote,
    size: usize,
) {
    let old_options = unsafe { read(old_options, old_size) };
    let old_votes = unsafe { read(old_votes, old_size) };
    let options = unsafe { read(options, size) };
    let votes = unsafe { write(votes, size) };
    for (option, &vote) in old_options.iter().zip(old_votes) {
        if let Some(index) = unsafe { first_match(options, option) } {
            votes[index] = vote;
        }
    }
}

#[no_mangle]
pub unsafe extern "C" fn td_poll_apply_results(
    options: *const OptionBytes,
    votes: *mut Vote,
    size: usize,
    results: *const ResultRow,
    result_size: usize,
    matches: *mut usize,
    has_results: u8,
    minimal: u8,
    total: *mut i32,
    incoming_total: i32,
    can_view_stats: *mut u8,
    incoming_can_view_stats: u8,
) -> u8 {
    let options = unsafe { read(options, size) };
    let votes = unsafe { write(votes, size) };
    let results = unsafe { read(results, result_size) };
    let matches = unsafe { write(matches, result_size) };
    let total = unsafe { &mut *total };
    let can_view_stats = unsafe { &mut *can_view_stats };
    let mut changed = *total != incoming_total;
    *total = incoming_total;
    if minimal == 0 || incoming_can_view_stats != 0 {
        changed |= *can_view_stats != incoming_can_view_stats;
        *can_view_stats = incoming_can_view_stats;
    }
    if has_results != 0 {
        for (result, matched) in results.iter().zip(matches) {
            let index = unsafe { first_match(options, &result.option) };
            *matched = index.unwrap_or(size);
            if let Some(index) = index {
                let vote = &mut votes[index];
                let previous = *vote;
                if result.has_count != 0 {
                    vote.count = result.vote.count;
                }
                if minimal == 0 {
                    vote.chosen = result.vote.chosen;
                }
                vote.correct |= result.vote.correct;
                // Duplicate rows can change a vote and then restore it.
                changed |= *vote != previous;
            }
        }
    } else if minimal == 0 && incoming_total == 0 {
        for vote in votes {
            changed |= vote.chosen != 0;
            vote.chosen = 0;
        }
    }
    u8::from(changed)
}

#[no_mangle]
pub extern "C" fn td_poll_auto_close_reload_delay(closed: u8) -> i64 {
    if closed == 0 {
        1_000
    } else {
        0
    }
}

#[no_mangle]
pub extern "C" fn td_poll_reload_eligible(closed: u8, last_update: i64, now: i64) -> u8 {
    const SHORT_POLL_TIMEOUT: i128 = 30_000;
    let throttled =
        last_update > 0 && i128::from(last_update) + SHORT_POLL_TIMEOUT > i128::from(now);
    u8::from(!throttled && (closed == 0 || last_update < 0))
}
