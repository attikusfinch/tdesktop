use std::ffi::c_void;

const MAX_ITEMS: usize = 5;

#[repr(C)]
pub struct RowEnd {
    width: i32,
    finalize: bool,
}

#[no_mangle]
pub extern "C" fn td_mosaic_finalize_row(
    count: i32,
    sum_width: i32,
    big_width: i32,
    force: bool,
) -> RowEnd {
    let full = count as usize >= MAX_ITEMS || sum_width >= big_width;
    RowEnd {
        width: if full { sum_width } else { 0 },
        finalize: count > 0 && (full || force),
    }
}

#[no_mangle]
pub unsafe extern "C-unwind" fn td_mosaic_layout_row(
    order: *const i32,
    count: i32,
    mut desired: i32,
    mut available: i32,
    skip: i32,
    min_width: i32,
    context: *mut c_void,
    max_width: extern "C-unwind" fn(*mut c_void, i32) -> i32,
    resize: extern "C-unwind" fn(*mut c_void, i32, i32),
) {
    let order = unsafe { std::slice::from_raw_parts(order, count as usize) };
    for &index in order {
        let maximum = max_width(context, index);
        let width = if desired != 0 {
            maximum * available / desired
        } else {
            maximum
        };
        let actual = width.max(min_width);
        resize(context, index, actual);
        if desired != 0 {
            available -= actual;
            desired -= max_width(context, index);
            if index > 0 {
                available -= skip;
                desired -= skip;
            }
        }
    }
}

#[no_mangle]
pub unsafe extern "C" fn td_mosaic_hit_axis(
    point: *mut i32,
    count: i32,
    skip: i32,
    context: *const c_void,
    extent: extern "C" fn(*const c_void, i32) -> i32,
) -> i32 {
    let point = unsafe { &mut *point };
    if *point < 0 {
        return -1;
    }
    for index in 0..count {
        let size = extent(context, index);
        if *point < size {
            return index;
        }
        *point -= size;
        // The gap before an item can produce a negative item-local coordinate.
        *point -= skip;
    }
    -1
}

#[repr(C)]
pub struct Reuse {
    row: i32,
    columns: i32,
    resume: i32,
}

#[no_mangle]
pub extern "C" fn td_mosaic_reuse_rows(
    matched: i32,
    count: i32,
    row: i32,
    column: i32,
    previous_count: i32,
) -> Reuse {
    if matched == count {
        Reuse {
            row,
            columns: column,
            resume: matched,
        }
    } else {
        // Rebuild the preceding row when a new result follows it.
        let (row, rewind) = if row > 0 && column == 0 {
            (row - 1, previous_count)
        } else {
            (row, column)
        };
        Reuse {
            row,
            columns: 0,
            resume: matched - rewind,
        }
    }
}
