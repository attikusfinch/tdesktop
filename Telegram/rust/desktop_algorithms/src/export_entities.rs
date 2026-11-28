use std::collections::HashMap;
use std::slice;

#[repr(C)]
pub struct Range {
    start: i32,
    length: i32,
}

#[repr(C)]
pub struct Part {
    start: i32,
    length: i32,
    entity: i64,
}

#[repr(C)]
pub struct Key {
    data: *const u16,
    size: i64,
}

#[no_mangle]
pub unsafe extern "C" fn desktop_export_entity_parts(
    text_size: i32,
    ranges: *const Range,
    count: i64,
    parts: *mut Part,
) -> i64 {
    let count = count as usize;
    let ranges = if count == 0 {
        &[]
    } else {
        unsafe { slice::from_raw_parts(ranges, count) }
    };
    let parts = unsafe { slice::from_raw_parts_mut(parts, 2 * count + 1) };
    let mut written = 0;
    let mut offset = 0;
    for (index, range) in ranges.iter().enumerate() {
        let start = range.start;
        let length = range.length;
        if start < offset || start > text_size || length <= 0 || length > text_size - start {
            continue;
        }
        if start > offset {
            parts[written] = Part {
                start: offset,
                length: start - offset,
                entity: -1,
            };
            written += 1;
        }
        parts[written] = Part {
            start,
            length,
            entity: index as i64,
        };
        written += 1;
        offset = start + length;
    }
    if offset < text_size {
        parts[written] = Part {
            start: offset,
            length: text_size - offset,
            entity: -1,
        };
        written += 1;
    }
    written as i64
}

#[no_mangle]
pub unsafe extern "C" fn desktop_export_reaction_groups(
    keys: *const Key,
    count: i64,
    groups: *mut i64,
) -> i64 {
    if count == 0 {
        return 0;
    }
    let keys = unsafe { slice::from_raw_parts(keys, count as usize) };
    let groups = unsafe { slice::from_raw_parts_mut(groups, count as usize) };
    let mut by_key = HashMap::new();
    for (key, group) in keys.iter().zip(groups) {
        let units = if key.size == 0 {
            &[]
        } else {
            unsafe { slice::from_raw_parts(key.data, key.size as usize) }
        };
        let next = by_key.len() as i64;
        *group = *by_key.entry(units).or_insert(next);
    }
    by_key.len() as i64
}
