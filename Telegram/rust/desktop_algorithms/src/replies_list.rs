// Telegram Desktop. See LEGAL for license and copyright information.

#[repr(C)]
pub struct RepliesListWindow {
    begin: usize,
    end: usize,
    nearest: i64,
    skipped_before: i32,
    skipped_after: i32,
    requests: u32,
}

#[repr(C)]
pub struct RepliesListEdit {
    index: usize,
    full_count: i32,
    action: u8,
    publish_count: u8,
}

unsafe fn ids<'a>(data: *const i64, length: usize) -> &'a [i64] {
    if length == 0 {
        &[]
    } else {
        unsafe { std::slice::from_raw_parts(data, length) }
    }
}

fn public_count(value: i64) -> i32 {
    value.clamp(i64::from(i32::MIN), i64::from(i32::MAX)) as i32
}

/// # Safety
/// The native MsgId array must have i64 layout. All non-null input pointers
/// must be readable for the call, and out must be writable and disjoint.
#[no_mangle]
pub unsafe extern "C" fn tg_replies_list_window(
    data: *const i64,
    length: usize,
    around: i64,
    root: i64,
    limit_before: i32,
    limit_after: i32,
    before: *const i32,
    after: *const i32,
    out: *mut RepliesListWindow,
) {
    let list = unsafe { ids(data, length) };
    let before = unsafe { before.as_ref().copied() };
    let after = unsafe { after.as_ref().copied() };
    let mut window = RepliesListWindow {
        begin: 0,
        end: 0,
        nearest: 0,
        skipped_before: 0,
        skipped_after: 0,
        requests: 0,
    };
    if list.is_empty()
        || ((around == 0 || around > list[0]) && after != Some(0))
        || (around > 0 && around < list[length - 1] && before != Some(0))
    {
        window.requests = 1;
    } else {
        let pivot = if around == 0 {
            length
        } else {
            list.partition_point(|&id| id > around)
        };
        let wanted_before = (i64::from(limit_before) + 1).max(0) as usize;
        let wanted_after = limit_after.max(0) as usize;
        let use_before = (length - pivot).min(wanted_before);
        let use_after = pivot.min(wanted_after);
        window.begin = pivot - use_after;
        window.end = pivot + use_before;
        window.skipped_before =
            public_count(i64::from(before.unwrap_or(0)) + (length - window.end) as i64);
        window.skipped_after = public_count(i64::from(after.unwrap_or(0)) + window.begin as i64);
        window.requests = (u32::from(use_before < wanted_before) << 1)
            | (u32::from(use_after < wanted_after) << 2);

        // The preceding entry can be the root, even though the root is
        // omitted from the emitted slice.
        let selected = &list[window.begin..window.end];
        let mut last = 0;
        for (index, &id) in selected.iter().enumerate() {
            if id == root {
                continue;
            }
            last = id;
            if id < around {
                last = selected[index.saturating_sub(1)];
                break;
            }
        }
        window.nearest = last;
    }
    unsafe { out.write(window) };
}

/// # Safety
/// Same pointer and layout requirements as tg_replies_list_window.
#[no_mangle]
pub unsafe extern "C" fn tg_replies_list_edit(
    data: *const i64,
    length: usize,
    id: i64,
    destroyed: u8,
    before: *const i32,
    after: *const i32,
    full_count: *const i32,
    out: *mut RepliesListEdit,
) {
    let list = unsafe { ids(data, length) };
    let before = unsafe { before.as_ref().copied() };
    let after = unsafe { after.as_ref().copied() };
    let known = unsafe { full_count.as_ref().copied() };
    let index = list.partition_point(|&existing| existing > id);
    let present = list.get(index) == Some(&id);
    let (action, delta) = if destroyed != 0 && present {
        (2, -1)
    } else if destroyed == 0 && !present && after == Some(0) {
        (1, 1)
    } else {
        (0, 0)
    };
    let count = if action == 0 {
        None
    } else if let (Some(before), Some(after)) = (before, after) {
        let total = i64::from(before) + length as i64 + i64::from(delta) + i64::from(after);
        // Native list.size() makes this an unsigned sum, narrowed to int
        // when the updated count is published. Keep its low 32 bits.
        Some(total as i32)
    } else {
        known
            .filter(|&count| delta > 0 || count > 0)
            .map(|count| count.saturating_add(delta))
    };
    unsafe {
        out.write(RepliesListEdit {
            index,
            full_count: count.unwrap_or(0),
            action,
            publish_count: u8::from(count.is_some()),
        })
    };
}

#[repr(C)]
pub struct RepliesListPlacement {
    id: i64,
    date: i32,
    server: u8,
}

#[cfg(test)]
mod tests {
    use super::*;
    use std::{mem::MaybeUninit, ptr};

    #[test]
    fn adding_to_a_full_known_range_preserves_native_count_narrowing() {
        let mut out = MaybeUninit::uninit();
        let edit = unsafe {
            tg_replies_list_edit(
                ptr::null(),
                0,
                1,
                0,
                &i32::MAX,
                &0,
                ptr::null(),
                out.as_mut_ptr(),
            );
            out.assume_init()
        };
        assert_eq!(edit.action, 1);
        assert_eq!(edit.publish_count, 1);
        assert_eq!(edit.full_count, i32::MIN);
    }
}

/// # Safety
/// Rows and order must reference disjoint valid arrays of length entries,
/// with order writable. slice_length must be in 1..=length.
/// skipped_before must be null or writable and disjoint from both arrays.
#[no_mangle]
pub unsafe extern "C" fn tg_replies_list_place_local(
    rows: *const RepliesListPlacement,
    length: usize,
    slice_length: usize,
    skipped_before: *mut i32,
    order: *mut usize,
) -> usize {
    let rows = unsafe { std::slice::from_raw_parts(rows, length) };
    let order = unsafe { std::slice::from_raw_parts_mut(order, length) };
    let mut skipped_before = unsafe { skipped_before.as_mut() };
    let mut visible = slice_length;
    for (index, slot) in order[..visible].iter_mut().enumerate() {
        *slot = index;
    }
    for index in slice_length..length {
        let row = &rows[index];
        let position = if row.date < rows[order[0]].date {
            if skipped_before.as_deref().copied() != Some(0) {
                if let Some(count) = skipped_before.as_deref_mut() {
                    *count = count.saturating_add(1);
                }
                continue;
            }
            0
        } else {
            // The injected root album/divider can make dates nonmonotonic.
            // Keep the native reverse search and its equal-date tie rules.
            order[..visible]
                .iter()
                .rposition(|&other| {
                    let other = &rows[other];
                    other.date < row.date
                        || (other.date == row.date && (other.server != 0 || other.id < row.id))
                })
                .map_or(0, |position| position + 1)
        };
        order.copy_within(position..visible, position + 1);
        order[position] = index;
        visible += 1;
    }
    visible
}
