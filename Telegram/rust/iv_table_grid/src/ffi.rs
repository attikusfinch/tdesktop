use super::*;
use std::{panic::catch_unwind, ptr, slice};

#[repr(C)]
struct GridView {
    cells: *const CellReference,
    cell_count: usize,
    row_count: i32,
    column_count: i32,
}

// The caller supplies initialized arrays and an output view. Each row end is
// exclusive, and the last end equals span_count. Null arrays are valid at length zero.
#[no_mangle]
unsafe extern "C" fn iv_table_grid_build(
    spans: *const CellSpan,
    span_count: usize,
    row_ends: *const usize,
    row_count: usize,
    limits: *const FfiLimits,
    view: *mut GridView,
) -> *mut Grid {
    catch_unwind(|| {
        let spans = unsafe { input_slice(spans, span_count) };
        let row_ends = unsafe { input_slice(row_ends, row_count) };
        let mut start = 0;
        let rows: Vec<_> = row_ends
            .iter()
            .map(|&end| {
                let row = &spans[start..end];
                start = end;
                row
            })
            .collect();
        let grid = Box::new(match unsafe { limits.as_ref() } {
            Some(limits) => build_grid(
                &rows,
                Limits {
                    max_rows: limits.max_rows,
                    max_columns: limits.max_columns,
                    max_cells: limits.max_cells,
                },
            ),
            None => build_grid_unlimited(&rows),
        });
        unsafe {
            view.write(GridView {
                cells: grid.cells.as_ptr(),
                cell_count: grid.cells.len(),
                row_count: grid.row_count,
                column_count: grid.column_count,
            });
        }
        Box::into_raw(grid)
    })
    .unwrap_or(ptr::null_mut())
}

#[repr(C)]
struct FfiLimits {
    max_rows: i32,
    max_columns: i32,
    max_cells: i64,
}

unsafe fn input_slice<'a, T>(data: *const T, len: usize) -> &'a [T] {
    if len == 0 {
        &[]
    } else {
        unsafe { slice::from_raw_parts(data, len) }
    }
}

// Views borrow immutable Rust storage for the lifetime of the handle.
#[no_mangle]
unsafe extern "C" fn iv_table_grid_row(
    handle: *const Grid,
    index: usize,
    len: *mut usize,
) -> *const u8 {
    let occupancy = unsafe { &(*handle).occupancy };
    let Some(row) = occupancy.get(index) else {
        unsafe { len.write(0) };
        return ptr::null();
    };
    unsafe { len.write(row.len()) };
    // Rust bool occupies one byte and has the byte representation 0 or 1.
    row.as_ptr().cast()
}

#[no_mangle]
unsafe extern "C" fn iv_table_grid_free(handle: *mut Grid) {
    if !handle.is_null() {
        drop(unsafe { Box::from_raw(handle) });
    }
}
