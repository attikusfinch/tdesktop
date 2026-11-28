use iv_table_grid::{
    build_grid, clamp_table_colspan, clamp_table_rowspan, first_available_table_column,
    mark_table_slots, normalize_table_span, CellSpan, Limits, Occupancy,
};
use std::ffi::c_void;

#[repr(C)]
pub struct Update {
    row: usize,
    cell: usize,
    rowspan: i32,
}

#[repr(C)]
pub struct Entry {
    row: usize,
    cell: usize,
    rowspan: i32,
}

type Apply = unsafe extern "C" fn(*mut c_void, *const Update, usize, *const Entry, usize);

fn fill_before(
    occupancy: &mut Occupancy,
    destination: &mut Vec<Entry>,
    colspan: i32,
    target: i32,
    max_columns: i32,
) {
    loop {
        let fit = first_available_table_column(occupancy, 0, 1, colspan, max_columns);
        if fit < 0 || fit >= target {
            break;
        }
        let first = first_available_table_column(occupancy, 0, 1, 1, max_columns);
        mark_table_slots(occupancy, 0, first, 1, 1);
        destination.push(Entry {
            row: 0,
            cell: 0,
            rowspan: 0,
        });
    }
}

/// The cumulative row ends and span array must remain valid through the callback.
#[no_mangle]
pub unsafe extern "C" fn iv_table_remove_rows(
    spans: *const CellSpan,
    ends: *const usize,
    row_count: usize,
    limits: Limits,
    from: i32,
    till: i32,
    context: *mut c_void,
    apply: Apply,
) {
    if from < 0 || till <= from || till as usize > row_count {
        return;
    }
    let ends = unsafe { std::slice::from_raw_parts(ends, row_count) };
    let span_count = ends[row_count - 1];
    let spans = if span_count == 0 {
        &[]
    } else {
        unsafe { std::slice::from_raw_parts(spans, span_count) }
    };
    let grid_rows = row_count.min(limits.max_rows.max(0) as usize);
    let mut row_start = 0;
    let rows: Vec<_> = ends[..grid_rows]
        .iter()
        .map(|&end| {
            let row = &spans[row_start..end];
            row_start = end;
            row
        })
        .collect();
    let grid = build_grid(&rows, limits);
    let cells = &grid.cells;
    let mut references = cells.iter().peekable();
    let mut occupancy = vec![Vec::new()];
    let mut staged = Vec::new();
    let mut updates = Vec::new();
    let mut start = 0;
    for (row, &end) in ends.iter().take(till as usize + 1).enumerate() {
        if row == till as usize && staged.is_empty() {
            break;
        }
        for (cell, span) in spans[start..end].iter().enumerate() {
            let reference = references.next_if(|r| (r.row_index, r.cell_index) == (row, cell));
            if row == till as usize {
                staged.push((
                    Entry {
                        row,
                        cell,
                        rowspan: span.rowspan.max(1),
                    },
                    reference,
                ));
                continue;
            }
            let row_index = row as i32;
            let cell_till =
                row_index + clamp_table_rowspan(span.rowspan, row_index, row_count as i32);
            let covered = cell_till.min(till) - row_index.max(from);
            if covered <= 0 {
                continue;
            }
            let rowspan = (normalize_table_span(span.rowspan) - covered).max(1);
            updates.push(Update { row, cell, rowspan });
            if cell_till <= till {
                continue;
            }
            if row_index >= from {
                staged.push((Entry { row, cell, rowspan }, reference));
            } else if let Some(r) = reference {
                mark_table_slots(
                    &mut occupancy,
                    0,
                    r.column_from,
                    1,
                    r.column_till - r.column_from,
                );
            }
        }
        start = end;
    }
    staged.sort_by_key(|(_, r)| r.map_or(i32::MAX, |r| r.column_from));
    if matches!(staged.last(), Some((_, None))) {
        occupancy.resize_with((grid.row_count - till).max(1) as usize, Vec::new);
        for r in cells {
            let start = r.row_from.max(till + 1);
            mark_table_slots(
                &mut occupancy,
                start - till,
                r.column_from,
                r.row_till - start,
                r.column_till - r.column_from,
            );
        }
    }
    let mut destination = Vec::with_capacity(staged.len());
    for (entry, reference) in staged {
        let start = entry
            .row
            .checked_sub(1)
            .map_or(0, |previous| ends[previous]);
        let colspan = normalize_table_span(spans[start + entry.cell].colspan);
        if let Some(r) = reference {
            fill_before(
                &mut occupancy,
                &mut destination,
                colspan,
                r.column_from,
                limits.max_columns,
            );
            mark_table_slots(
                &mut occupancy,
                0,
                r.column_from,
                1,
                r.column_till - r.column_from,
            );
        } else {
            let rowspan =
                clamp_table_rowspan(entry.rowspan, from, row_count as i32 - (till - from));
            let placed =
                first_available_table_column(&occupancy, 0, rowspan, colspan, limits.max_columns);
            let target = if placed < 0 {
                limits.max_columns
            } else {
                placed
            };
            fill_before(
                &mut occupancy,
                &mut destination,
                colspan,
                target,
                limits.max_columns,
            );
            if placed >= 0 {
                mark_table_slots(
                    &mut occupancy,
                    0,
                    placed,
                    rowspan,
                    clamp_table_colspan(colspan, placed, limits.max_columns),
                );
            }
        }
        destination.push(entry);
    }
    unsafe {
        apply(
            context,
            updates.as_ptr(),
            updates.len(),
            destination.as_ptr(),
            destination.len(),
        )
    };
}
