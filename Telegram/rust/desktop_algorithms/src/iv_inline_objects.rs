/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/

use std::{ffi::c_void, slice};

const INT_MAX: i64 = i32::MAX as i64;

unsafe fn borrowed<'a, T>(data: *const T, count: usize) -> &'a [T] {
    if count == 0 {
        return &[];
    }
    // The bridge lends initialized storage for this call.
    slice::from_raw_parts(data, count)
}

struct Run {
    from: i64,
    value: i64,
    constant: bool,
}

impl Run {
    fn at(&self, boundary: i64) -> i64 {
        if self.constant {
            self.value
        } else {
            self.value + boundary - self.from
        }
    }
}

pub struct OffsetMap {
    runs: Vec<Run>,
    size: i64,
}

impl OffsetMap {
    fn split(&mut self, value: i64) -> usize {
        let mut till = self.size + 1;
        for index in (0..self.runs.len()).rev() {
            let run = &self.runs[index];
            if run.at(till - 1) < value {
                return index + 1;
            }
            if run.value < value {
                let from = run.from + value - run.value;
                self.runs.insert(
                    index + 1,
                    Run {
                        from,
                        value,
                        constant: false,
                    },
                );
                return index + 1;
            }
            till = run.from;
        }
        0
    }
}

#[no_mangle]
pub extern "C" fn td_iv_inline_offsets_create(size: i64) -> *mut OffsetMap {
    let mut runs = Vec::new();
    if (0..INT_MAX).contains(&size) {
        runs.push(Run {
            from: 0,
            value: 0,
            constant: false,
        });
    }
    Box::into_raw(Box::new(OffsetMap { runs, size }))
}

#[no_mangle]
pub unsafe extern "C" fn td_iv_inline_offsets_destroy(map: *mut OffsetMap) {
    if !map.is_null() {
        drop(Box::from_raw(map));
    }
}

#[no_mangle]
pub unsafe extern "C" fn td_iv_inline_offsets_replace(
    map: *mut OffsetMap,
    size: i64,
    position: i64,
    length: i64,
    added: i64,
) {
    let map = &mut *map;
    let till = position + length;
    if map.runs.is_empty() {
        return;
    }
    if position < 0 || length < 0 || till > size || size - length + added >= INT_MAX {
        map.runs.clear();
        return;
    }
    let moved = if length != 0 { position + 1 } else { position };
    let from = map.split(moved);
    let shifted = map.split(till);
    for run in &mut map.runs[shifted..] {
        run.value += added - length;
    }
    if from != shifted {
        map.runs[from].value = position + added;
        map.runs[from].constant = true;
        map.runs.drain(from + 1..shifted);
    }
}

#[no_mangle]
pub unsafe extern "C" fn td_iv_inline_offsets_count(map: *const OffsetMap) -> usize {
    let map = &*map;
    if map.runs.is_empty() {
        0
    } else {
        (map.size + 1) as usize
    }
}

#[no_mangle]
pub unsafe extern "C" fn td_iv_inline_offsets_write(map: *const OffsetMap, output: *mut i32) {
    let map = &*map;
    for (index, run) in map.runs.iter().enumerate() {
        let till = map
            .runs
            .get(index + 1)
            .map_or(map.size + 1, |next| next.from);
        for boundary in run.from..till {
            output.add(boundary as usize).write(run.at(boundary) as i32);
        }
    }
}

#[no_mangle]
pub unsafe extern "C" fn td_iv_inline_offsets_trim(
    offsets: *mut i32,
    count: usize,
    size: i64,
    leading: i64,
    length: i64,
) -> bool {
    if count == 0 {
        return false;
    }
    let offsets = slice::from_raw_parts_mut(offsets, count);
    if offsets[0] != 0
        || i64::from(offsets[count - 1]) != size
        || offsets.windows(2).any(|pair| pair[0] > pair[1])
    {
        return false;
    }
    for offset in offsets {
        *offset = (i64::from(*offset) - leading).clamp(0, length) as i32;
    }
    true
}

#[repr(C)]
#[derive(Clone, Copy)]
pub struct Range {
    offset: i32,
    length: i32,
    drop: bool,
}

#[no_mangle]
pub unsafe extern "C" fn td_iv_inline_rewrite_ranges(
    ranges: *mut Range,
    count: usize,
    selected: usize,
    added: i32,
    date: bool,
) {
    let ranges = slice::from_raw_parts_mut(ranges, count);
    let Range { offset, length, .. } = ranges[selected];
    let till = i64::from(offset) + i64::from(length);
    let delta = added.wrapping_sub(length);
    for (index, range) in ranges.iter_mut().enumerate() {
        if index == selected {
            range.drop = date;
            continue;
        }
        let start = i64::from(range.offset);
        let end = start + i64::from(range.length);
        if date {
            if start >= till {
                range.offset = range.offset.wrapping_add(delta);
            } else if end <= i64::from(offset) {
                continue;
            } else if start <= i64::from(offset) && end >= till {
                range.length = range.length.wrapping_add(delta);
            } else {
                range.drop = true;
            }
        } else if range.offset > offset {
            range.offset = range.offset.wrapping_add(delta);
        } else if end > i64::from(offset) {
            range.length = range.length.wrapping_add(delta);
        }
    }
}

#[repr(C)]
#[derive(Clone, Copy)]
pub struct Replacement {
    position: i32,
    skipped: i32,
    added: i32,
}

#[no_mangle]
pub unsafe extern "C" fn td_iv_inline_record_date(
    records: *const Replacement,
    count: usize,
    size: i64,
    position: i64,
    length: i64,
    added: i64,
    output: *mut Replacement,
) -> usize {
    let till = position + length;
    if position < 0 || length < 0 || till > size || size - length + added > INT_MAX {
        return 0;
    }
    let mut skipped = length;
    let mut before = 0;
    let mut result = Vec::with_capacity(count + 1);
    for &record in borrowed(records, count) {
        let from = i64::from(record.position);
        let to = from + i64::from(record.added);
        let edge = length > 0 && record.added == 0 && (from == position || from == till);
        if from >= position && to <= till && !edge {
            skipped += i64::from(record.skipped) - i64::from(record.added);
        } else if to <= position {
            result.push(record);
            before += 1;
        } else if from >= till && to <= size {
            result.push(Replacement {
                position: (from - length + added) as i32,
                ..record
            });
        } else {
            return 0;
        }
    }
    let Ok(skipped) = i32::try_from(skipped) else {
        return 0;
    };
    if skipped < 0 {
        return 0;
    }
    result.insert(
        before,
        Replacement {
            position: position as i32,
            skipped,
            added: added as i32,
        },
    );
    output.copy_from_nonoverlapping(result.as_ptr(), result.len());
    result.len()
}

#[repr(C)]
pub struct Field {
    data: *const u16,
    size: usize,
}

#[no_mangle]
pub unsafe extern "C" fn td_iv_inline_serialize_fields(
    fields: *const Field,
    count: usize,
    separator: u16,
    rich_label: bool,
    context: *mut c_void,
    write: unsafe extern "C" fn(*mut c_void, *const u16, usize),
) {
    let fields = borrowed(fields, count);
    let mut result = Vec::new();
    for (index, field) in fields.iter().enumerate() {
        if index != 0 {
            // Rich labels start with text, followed by four fields per entity.
            let within_entity = rich_label && (index - 1) % 4 != 0;
            result.push(if within_entity {
                u16::from(b',')
            } else {
                separator
            });
        }
        result.extend_from_slice(borrowed(field.data, field.size));
    }
    write(context, result.as_ptr(), result.len());
}
