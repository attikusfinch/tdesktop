// This file is part of Telegram Desktop, the official desktop application
// for the Telegram messaging service.
// https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL

use std::mem::size_of;
use std::slice;

const HAS_RAW: u8 = 1;
const HAS_VALUE: u8 = 2;
const HAS_TYPE: u8 = 4;
const HAS_TASK: u8 = 8;

const IS_LIST: u8 = 1;
const IS_ORDERED: u8 = 2;
const IS_REVERSED: u8 = 4;
const HAS_START: u8 = 8;
const HAS_LIST_TYPE: u8 = 16;

#[repr(C)]
pub struct Row {
    value: i32,
    fields: u8,
}

#[repr(C)]
pub struct MarkerText {
    bytes: [u8; 11],
    size: u8,
}

#[repr(C)]
pub struct List {
    rows: *const Row,
    size: usize,
    start: i32,
    fields: u8,
    marker: MarkerText,
}

// Nonempty buffers must remain aligned, initialized and live for the call.
// Mutable buffers must be exclusively borrowed. Reject null nonempty buffers
// and lengths that cannot fit a Rust slice.
fn valid_buffer<T>(ptr: *const T, size: usize) -> bool {
    size == 0
        || (!ptr.is_null() && ptr.is_aligned() && size <= isize::MAX as usize / size_of::<T>())
}

unsafe fn read_rows(list: &List) -> Option<&[Row]> {
    if list.size == 0 {
        Some(&[])
    } else if valid_buffer(list.rows, list.size) && i32::try_from(list.size).is_ok() {
        Some(slice::from_raw_parts(list.rows, list.size))
    } else {
        None
    }
}

fn is_task(rows: &[Row], explicit: bool) -> bool {
    explicit || rows.iter().any(|row| row.fields & HAS_TASK != 0)
}

fn sequence<'a>(list: &List, rows: &'a [Row]) -> impl Iterator<Item = i32> + 'a {
    let reversed = list.fields & IS_REVERSED != 0;
    let step = if reversed { -1 } else { 1 };
    let start = if list.fields & HAS_START != 0 {
        list.start
    } else if reversed {
        rows.len() as i32
    } else {
        1
    };
    rows.iter().scan(start, move |next, row| {
        let value = if row.fields & HAS_VALUE != 0 {
            row.value
        } else {
            *next
        };
        *next = value.wrapping_add(step);
        Some(value)
    })
}

#[no_mangle]
pub extern "C" fn tdesktop_iv_lists_marker(text: MarkerText) -> u8 {
    marker(&text)
}

fn marker(text: &MarkerText) -> u8 {
    let Some(bytes) = text.bytes.get(..usize::from(text.size)) else {
        return 0;
    };
    match bytes {
        b"a" | b"lower-alpha" | b"lower-latin" => 1,
        b"A" | b"upper-alpha" | b"upper-latin" => 2,
        b"i" | b"lower-roman" => 3,
        b"I" | b"upper-roman" => 4,
        _ => 0,
    }
}

#[no_mangle]
pub extern "C" fn tdesktop_iv_lists_stored_marker(marker: u8, explicit_decimal: bool) -> u8 {
    match marker {
        1 => b'a',
        2 => b'A',
        3 => b'i',
        4 => b'I',
        _ if explicit_decimal => b'1',
        _ => 0,
    }
}

#[no_mangle]
pub unsafe extern "C" fn tdesktop_iv_lists_style(list: List) -> u8 {
    if list.fields & IS_ORDERED != 0 {
        0
    } else if read_rows(&list).is_some_and(|rows| is_task(rows, false)) {
        2
    } else {
        1
    }
}

#[no_mangle]
pub unsafe extern "C" fn tdesktop_iv_lists_is_task(list: List, explicit: bool) -> bool {
    read_rows(&list).is_some_and(|rows| is_task(rows, explicit))
}

#[no_mangle]
pub unsafe extern "C" fn tdesktop_iv_lists_value(list: List, index: i32, result: *mut i32) -> bool {
    if list.fields & (IS_LIST | IS_ORDERED) != (IS_LIST | IS_ORDERED)
        || index < 0
        || !valid_buffer(result, 1)
    {
        return false;
    }
    let Some(rows) = read_rows(&list) else {
        return false;
    };
    let Some(value) = sequence(&list, rows).nth(index as usize) else {
        return false;
    };
    result.write(value);
    true
}

#[no_mangle]
pub unsafe extern "C" fn tdesktop_iv_lists_supports_roman(
    list: List,
    from: i32,
    till: i32,
) -> bool {
    let Some(rows) = read_rows(&list) else {
        return false;
    };
    // The editor enables Roman numbering if any selected value supports it.
    let from = from.max(0) as usize;
    let till = (till.max(0) as usize).min(rows.len());
    sequence(&list, rows)
        .take(till)
        .skip(from)
        .any(|value| (1..=9999).contains(&value))
}

fn same_kind(first: &List, second: &List) -> bool {
    first.fields & second.fields & IS_LIST != 0 && (first.fields ^ second.fields) & IS_ORDERED == 0
}

#[no_mangle]
pub unsafe extern "C" fn tdesktop_iv_lists_join(
    first: List,
    second: List,
    seamless: bool,
    second_start_explicit: bool,
) -> bool {
    if !same_kind(&first, &second) {
        return false;
    }
    let (Some(left), Some(right)) = (read_rows(&first), read_rows(&second)) else {
        return false;
    };
    if is_task(left, false) != is_task(right, false) {
        return false;
    }
    if !seamless {
        return true;
    }
    if left.is_empty() || right.is_empty() {
        return false;
    }
    if first.fields & IS_ORDERED == 0 {
        return true;
    }
    if (first.fields | second.fields) & IS_REVERSED != 0
        || marker(&first.marker) != marker(&second.marker)
    {
        return false;
    }
    let own_numbering = second_start_explicit
        || second.fields & HAS_START != 0
        || right
            .iter()
            .any(|row| row.fields & (HAS_RAW | HAS_VALUE | HAS_TYPE) != 0);
    !own_numbering
        || sequence(&first, left)
            .last()
            .map(|value| value.wrapping_add(1))
            == sequence(&second, right).next()
}

#[no_mangle]
pub unsafe extern "C" fn tdesktop_iv_lists_clipboard_match(
    list: List,
    clipboard: List,
    explicit_task: bool,
    same_metadata: bool,
) -> bool {
    if !same_kind(&list, &clipboard) || (list.fields & IS_ORDERED != 0 && !same_metadata) {
        return false;
    }
    let (Some(left), Some(right)) = (read_rows(&list), read_rows(&clipboard)) else {
        return false;
    };
    is_task(left, false) == is_task(right, explicit_task)
}

#[no_mangle]
pub unsafe extern "C" fn tdesktop_iv_lists_adopt_task(list: List, state: u8) -> u8 {
    if list.fields & IS_ORDERED != 0 || !tdesktop_iv_lists_is_task(list, false) {
        0
    } else {
        state.max(1)
    }
}

#[no_mangle]
pub extern "C" fn tdesktop_iv_lists_split_task(state: u8) -> u8 {
    if state == 2 {
        1
    } else {
        state
    }
}

#[no_mangle]
pub unsafe extern "C" fn tdesktop_iv_lists_normalize(
    rows: *mut Row,
    size: usize,
    list_fields: u8,
    operation: u8,
    from: i32,
    till: i32,
) -> u8 {
    let is_ordered = list_fields & IS_ORDERED != 0;
    if list_fields & IS_LIST == 0 || !valid_buffer(rows, size) {
        return 0;
    }
    let (mask, reset_list) = match operation {
        0 if is_ordered => (HAS_RAW, false),
        1 if is_ordered => (HAS_TYPE, false),
        2 => (HAS_TASK, false),
        3 => (HAS_RAW | HAS_VALUE | HAS_TYPE, true),
        4 if !is_ordered => (HAS_RAW | HAS_VALUE | HAS_TYPE, true),
        _ => return 0,
    };
    let mut changed = if reset_list && list_fields & (IS_REVERSED | HAS_START | HAS_LIST_TYPE) != 0
    {
        2
    } else {
        0
    };
    if size != 0 {
        let rows = slice::from_raw_parts_mut(rows, size);
        let (from, till) = if operation == 0 {
            let from = (from.max(0) as usize).min(size);
            (from, (till.max(0) as usize).clamp(from, size))
        } else {
            (0, size)
        };
        for row in &mut rows[from..till] {
            if row.fields & mask != 0 {
                row.fields &= !mask;
                changed |= 1;
            }
        }
    }
    changed
}
