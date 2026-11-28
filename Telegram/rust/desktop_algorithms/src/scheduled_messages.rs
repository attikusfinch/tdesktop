use std::collections::HashSet;
use std::slice;

#[repr(C)]
pub struct Position {
    id: i64,
    date: i32,
    index: usize,
}

#[repr(C)]
pub struct SnapshotItem {
    identity: usize,
    sending: u8,
    failed: u8,
}

#[no_mangle]
pub extern "C" fn td_scheduled_convert_id(id: i64, server_max: i64, to_local: u8) -> i64 {
    let offset = server_max + 1;
    if to_local != 0 {
        id + offset
    } else {
        id - offset
    }
}

#[no_mangle]
pub unsafe extern "C" fn td_scheduled_sort(positions: *mut Position, count: usize) {
    if count < 2 {
        return;
    }
    let positions = unsafe { slice::from_raw_parts_mut(positions, count) };
    positions.sort_unstable_by_key(|item| (item.date, item.id));
}

#[no_mangle]
pub unsafe extern "C" fn td_scheduled_snapshot_removals(
    items: *const SnapshotItem,
    count: usize,
    received: *const usize,
    received_count: usize,
    empty_snapshot: u8,
    remove: *mut u8,
) {
    if count == 0 {
        return;
    }
    let received: HashSet<_> = if received_count == 0 {
        HashSet::new()
    } else {
        unsafe { slice::from_raw_parts(received, received_count) }
            .iter()
            .copied()
            .collect()
    };
    let items = unsafe { slice::from_raw_parts(items, count) };
    let remove = unsafe { slice::from_raw_parts_mut(remove, count) };
    for (item, remove) in items.iter().zip(remove) {
        // The empty-response path also preserves failed local sends.
        *remove = u8::from(
            item.sending == 0
                && (empty_snapshot == 0 || item.failed == 0)
                && !received.contains(&item.identity),
        );
    }
}

#[no_mangle]
pub extern "C" fn td_scheduled_request_due(
    in_flight: u8,
    received: i64,
    now: i64,
    limit: i64,
    cleanup: u8,
) -> u8 {
    u8::from(
        in_flight == 0
            && ((cleanup == 0 && received <= 0) || received.saturating_add(limit) <= now),
    )
}
