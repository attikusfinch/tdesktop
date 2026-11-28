// Copyright information: https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL

use std::ops::Range;
use std::slice;

#[repr(C)]
pub struct Minimum {
    column: i32,
    colspan: i32,
    width: i32,
}

#[repr(C)]
pub struct Cell {
    row: i32,
    column: i32,
    rowspan: i32,
    colspan: i32,
    preferred_width: i32,
    height: i32,
}

#[repr(C)]
pub struct CellWidth {
    left: i32,
    width: i32,
    text_width: i32,
}

fn span(start: i32, count: i32, len: usize) -> Range<usize> {
    let from = start.clamp(0, len as i32) as usize;
    let to = start.saturating_add(count).clamp(0, len as i32) as usize;
    from..to.max(from)
}

fn extent(sizes: &[i32], border: i32) -> i32 {
    sizes.iter().sum::<i32>() + sizes.len().saturating_sub(1) as i32 * border
}

fn spread(sizes: &mut [i32], delta: i32) {
    if sizes.is_empty() || delta <= 0 {
        return;
    }
    let base = delta / sizes.len() as i32;
    let tail = (delta % sizes.len() as i32) as usize;
    for (i, size) in sizes.iter_mut().enumerate() {
        *size += base + i32::from(i < tail);
    }
}

fn grow(sizes: &mut [i32], deficits: &mut [i32], extra: &mut i32) {
    while *extra > 0 {
        let active = deficits.iter().filter(|&&deficit| deficit > 0).count() as i32;
        if active == 0 {
            break;
        }
        let step = (*extra / active).max(1);
        for (size, deficit) in sizes.iter_mut().zip(deficits.iter_mut()) {
            let delta = (*deficit).min(step).min(*extra);
            *size += delta;
            *deficit -= delta;
            *extra -= delta;
        }
    }
}

// The bridge borrows disjoint caller-owned buffers for each call. Empty C++
// vectors can have null data pointers, so handle zero lengths before slicing.
unsafe fn input<'a, T>(ptr: *const T, len: usize) -> &'a [T] {
    if len == 0 {
        &[]
    } else {
        unsafe { slice::from_raw_parts(ptr, len) }
    }
}

unsafe fn output<'a, T>(ptr: *mut T, len: usize) -> &'a mut [T] {
    if len == 0 {
        &mut []
    } else {
        unsafe { slice::from_raw_parts_mut(ptr, len) }
    }
}

#[no_mangle]
pub unsafe extern "C" fn iv_article_table_minimum_columns(
    constraints: *const Minimum,
    constraint_count: usize,
    empty_minimum: i32,
    border: i32,
    columns: *mut i32,
    column_count: usize,
) {
    let constraints = unsafe { input(constraints, constraint_count) };
    let columns = unsafe { output(columns, column_count) };
    columns.fill(empty_minimum);

    // The caller supplies single-column constraints before sorted spans.
    for constraint in constraints {
        let range = span(constraint.column, constraint.colspan, column_count);
        if range.len() == 1 {
            columns[range.start] = columns[range.start].max(constraint.width);
        } else {
            let sizes = &mut columns[range];
            let deficit = constraint.width - extent(sizes, border);
            spread(sizes, deficit);
        }
    }
}

#[no_mangle]
pub unsafe extern "C" fn iv_article_table_columns(
    cells: *const Cell,
    cell_count: usize,
    available: i32,
    padding: i32,
    border: i32,
    columns: *mut i32,
    column_count: usize,
    cell_widths: *mut CellWidth,
) -> i32 {
    let cells = unsafe { input(cells, cell_count) };
    let columns = unsafe { output(columns, column_count) };
    let cell_widths = unsafe { output(cell_widths, cell_count) };
    let mut extra = available.max(1) - extent(columns, border) - 2 * border;
    if extra > 0 {
        let mut deficits = vec![0; column_count];
        let mut spans = Vec::new();
        for cell in cells {
            let range = span(cell.column, cell.colspan, column_count);
            if range.len() == 1 {
                let i = range.start;
                deficits[i] = deficits[i].max(cell.preferred_width + padding - columns[i]);
            } else if !range.is_empty() {
                spans.push((cell, range));
            }
        }
        grow(columns, &mut deficits, &mut extra);
        spans.sort_unstable_by_key(|(cell, _)| (cell.colspan, cell.row, cell.column));
        for (cell, range) in spans {
            if extra == 0 {
                break;
            }
            let sizes = &mut columns[range];
            let delta = (cell.preferred_width + padding - extent(sizes, border)).clamp(0, extra);
            spread(sizes, delta);
            extra -= delta;
        }
        spread(columns, extra);
    }

    let mut right = border;
    let lefts: Vec<_> = columns
        .iter()
        .map(|width| {
            let left = right;
            right += width + border;
            left
        })
        .collect();
    for (cell, geometry) in cells.iter().zip(cell_widths) {
        let width = extent(
            &columns[span(cell.column, cell.colspan, column_count)],
            border,
        );
        let column = cell.column.clamp(0, column_count as i32 - 1) as usize;
        *geometry = CellWidth {
            left: lefts[column],
            width,
            text_width: (width - padding).max(1),
        };
    }
    right
}

#[no_mangle]
pub unsafe extern "C" fn iv_article_table_rows(
    cells: *const Cell,
    cell_count: usize,
    border: i32,
    rows: *mut i32,
    row_count: usize,
    cell_heights: *mut i32,
) {
    let cells = unsafe { input(cells, cell_count) };
    let rows = unsafe { output(rows, row_count) };
    let cell_heights = unsafe { output(cell_heights, cell_count) };
    rows.fill(0);
    let mut spans = Vec::new();
    for cell in cells {
        if cell.rowspan == 1 {
            let row = &mut rows[cell.row as usize];
            *row = (*row).max(cell.height);
        } else {
            spans.push(cell);
        }
    }
    spans.sort_unstable_by_key(|cell| (cell.rowspan, cell.row, cell.column));
    for cell in spans {
        let sizes = &mut rows[span(cell.row, cell.rowspan, row_count)];
        let deficit = cell.height - extent(sizes, border);
        spread(sizes, deficit);
    }
    for (cell, height) in cells.iter().zip(cell_heights) {
        *height = extent(&rows[span(cell.row, cell.rowspan, row_count)], border);
    }
}
