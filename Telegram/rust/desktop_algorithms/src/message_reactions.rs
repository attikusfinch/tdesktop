// Copyright Telegram Desktop. See ../../../LEGAL.

use std::collections::{HashMap, HashSet};
use std::slice;

#[repr(C)]
#[derive(Clone, Copy)]
pub struct Count {
    id: usize,
    count: i32,
    order: i32,
    my: u8,
    present: u8,
}

#[repr(C)]
pub struct LocalCount {
    count: i32,
    chosen: u8,
    target: u8,
    evict: u8,
}

#[repr(C)]
pub struct Recent {
    peer: u64,
    my: u8,
    big: u8,
}

// Empty C++ vectors can pass a null pointer.
unsafe fn input<'a, T>(data: *const T, size: usize) -> &'a [T] {
    if size == 0 {
        &[]
    } else {
        slice::from_raw_parts(data, size)
    }
}

unsafe fn output<'a, T>(data: *mut T, size: usize) -> &'a mut [T] {
    if size == 0 {
        &mut []
    } else {
        slice::from_raw_parts_mut(data, size)
    }
}

#[no_mangle]
pub unsafe extern "C" fn td_message_reactions_plan_add(
    rows: *mut LocalCount,
    size: usize,
    limit: i32,
    added_count: *mut i32,
) -> u8 {
    let rows = output(rows, size);
    if rows.iter().any(|row| row.chosen != 0 && row.target != 0) {
        return 0;
    }
    *added_count = rows
        .iter()
        .find(|row| row.target != 0)
        .map_or(1, |row| row.count.wrapping_add(1));
    let mut seen = 0;
    for row in rows {
        row.evict = 0;
        if row.chosen != 0 {
            if seen != limit {
                seen += 1;
            }
            if seen == limit {
                row.evict = 1;
                row.count = row.count.wrapping_sub(1);
            }
        }
    }
    1
}

#[no_mangle]
pub extern "C" fn td_message_reactions_decrement(count: i32, amount: i32, participant: u8) -> i32 {
    if participant != 0 && count <= amount {
        0
    } else {
        count.wrapping_sub(amount)
    }
}

#[no_mangle]
pub unsafe extern "C" fn td_message_reactions_filter_recent(
    recent: *const Recent,
    size: usize,
    peer: u64,
    mine: u8,
    remove: *mut u8,
) -> usize {
    let mut removed = 0;
    for (entry, remove) in input(recent, size).iter().zip(output(remove, size)) {
        let matches = if mine != 0 {
            entry.my != 0
        } else {
            entry.peer == peer
        };
        *remove = u8::from(matches);
        removed += usize::from(*remove);
    }
    removed
}

#[no_mangle]
pub unsafe extern "C" fn td_message_reactions_same_recent(
    a: *const Recent,
    b: *const Recent,
    size: usize,
) -> u8 {
    u8::from(
        input(a, size)
            .iter()
            .zip(input(b, size))
            .all(|(a, b)| a.peer == b.peer && a.my == b.my && a.big == b.big),
    )
}

#[no_mangle]
pub unsafe extern "C" fn td_message_reactions_counts_changed(
    current: *const Count,
    size: usize,
    incoming: *const Count,
    incoming_size: usize,
) -> u8 {
    let current = input(current, size);
    let mut counts = HashMap::new();
    for entry in current {
        counts.entry(entry.id).or_insert(entry.count);
    }
    let mut present = HashSet::new();
    for entry in input(incoming, incoming_size) {
        if counts.get(&entry.id).copied().unwrap_or(0) != entry.count {
            return 1;
        }
        present.insert(entry.id);
    }
    u8::from(current.iter().any(|entry| !present.contains(&entry.id)))
}

#[no_mangle]
pub unsafe extern "C" fn td_message_reactions_merge_counts(
    current: *mut Count,
    size: usize,
    incoming: *const Count,
    incoming_size: usize,
    min: u8,
    result_size: *mut usize,
    present_size: *mut usize,
) -> u8 {
    let rows = output(current, size + incoming_size);
    let mut indices = HashMap::new();
    for (index, entry) in rows[..size].iter().enumerate() {
        indices.entry(entry.id).or_insert(index);
    }

    let mut used = size;
    let mut changed = false;
    let mut present = HashSet::new();
    let mut order = HashMap::new();
    for update in input(incoming, incoming_size) {
        present.insert(update.id);
        if min == 0 && update.my != 0 {
            order.insert(update.id, update.order);
        }
        let index = *indices.entry(update.id).or_insert_with(|| {
            let index = used;
            used += 1;
            rows[index] = Count { my: 0, ..*update };
            changed = true;
            index
        });
        let entry = &mut rows[index];
        let my = if min != 0 { entry.my } else { update.my };
        changed |= entry.count != update.count || entry.my != my;
        entry.count = update.count;
        entry.my = my;
    }

    for entry in &mut rows[..used] {
        entry.present = u8::from(present.contains(&entry.id));
        entry.order = if !order.is_empty() && entry.my != 0 {
            order.get(&entry.id).copied().unwrap_or(0)
        } else {
            i32::MIN
        };
    }
    *result_size = used;
    *present_size = present.len();
    u8::from(changed || used != present.len())
}
