use std::collections::{BTreeMap, HashSet};
use std::slice;

#[repr(C)]
pub struct ShortcutRow {
    name: *const u16,
    length: usize,
    id: i32,
}

#[repr(C)]
pub struct ShortcutMessageRow {
    token: usize,
    sending: u8,
    failed: u8,
}

#[repr(C)]
pub struct ShortcutPosition {
    peer: u64,
    id: i64,
    date: i64,
    ordinal: usize,
}

#[repr(C)]
pub struct ShortcutHashRow {
    remote_id: i64,
    edit_date: i64,
}

unsafe fn input<'a, T>(ptr: *const T, size: usize) -> &'a [T] {
    if size == 0 {
        &[]
    } else {
        unsafe { slice::from_raw_parts(ptr, size) }
    }
}

#[no_mangle]
pub unsafe extern "C" fn tdesktop_shortcuts_reconcile(
    old: *const ShortcutRow,
    old_size: usize,
    server: *const ShortcutRow,
    server_size: usize,
    targets: *mut i32,
) {
    let mut occupied = HashSet::new();
    let mut first_by_name = BTreeMap::new();
    for row in unsafe { input(server, server_size) } {
        occupied.insert(row.id);
        let name = unsafe { input(row.name, row.length) };
        first_by_name.entry(name).or_insert(row.id);
    }
    for (index, row) in unsafe { input(old, old_size) }.iter().enumerate() {
        let mut target = 0;
        if !occupied.contains(&row.id) {
            let name = unsafe { input(row.name, row.length) };
            if let Some(first) = first_by_name.get_mut(name) {
                target = *first;
                if target == 0 {
                    // A zero ID still shadows later IDs with the same name.
                    *first = row.id.min(*first);
                }
            } else {
                first_by_name.insert(name, row.id);
            }
        }
        unsafe { targets.add(index).write(target) };
    }
}

#[no_mangle]
pub unsafe extern "C" fn tdesktop_shortcut_messages_keep(
    rows: *const ShortcutMessageRow,
    size: usize,
    received: *const usize,
    received_size: usize,
    keep_failed: u8,
    keep: *mut u8,
) {
    let received: HashSet<_> = unsafe { input(received, received_size) }
        .iter()
        .copied()
        .collect();
    for (index, row) in unsafe { input(rows, size) }.iter().enumerate() {
        let retain = row.sending != 0
            || (keep_failed != 0 && row.failed != 0)
            || received.contains(&row.token);
        unsafe { keep.add(index).write(u8::from(retain)) };
    }
}

#[no_mangle]
pub unsafe extern "C" fn tdesktop_shortcut_messages_order(
    rows: *mut ShortcutPosition,
    size: usize,
) -> u8 {
    if size < 2 {
        return 1;
    }
    let rows = unsafe { slice::from_raw_parts_mut(rows, size) };
    let key = |row: &ShortcutPosition| (row.date, row.peer, row.id);
    rows.sort_unstable_by_key(key);
    // Leave equal-key ordering to the original native sort.
    u8::from(!rows.windows(2).any(|pair| key(&pair[0]) == key(&pair[1])))
}

#[no_mangle]
pub unsafe extern "C" fn tdesktop_shortcut_messages_hash(
    rows: *const ShortcutHashRow,
    size: usize,
) -> u64 {
    let mut hash = 0u64;
    for row in unsafe { input(rows, size) }.iter().rev() {
        for value in [row.remote_id, row.edit_date] {
            hash ^= hash >> 21;
            hash ^= hash << 35;
            hash ^= hash >> 4;
            hash = hash.wrapping_add(value as u64);
        }
    }
    hash
}

#[no_mangle]
pub extern "C" fn tdesktop_shortcut_messages_can_request(
    active: u8,
    received: i64,
    now: i64,
    interval: i64,
) -> u8 {
    u8::from(active == 0 && (received <= 0 || received.saturating_add(interval) <= now))
}
