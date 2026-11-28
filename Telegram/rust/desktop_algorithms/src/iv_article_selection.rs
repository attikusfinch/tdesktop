#[repr(C)]
#[derive(Clone, Copy, PartialEq, Eq, PartialOrd, Ord)]
pub struct Position {
    segment: i32,
    offset: i32,
}

#[repr(C)]
#[derive(Clone, Copy)]
pub struct Selection {
    from: Position,
    to: Position,
}

#[repr(C)]
#[derive(Clone, Copy)]
pub struct Interval {
    from: i32,
    till: i32,
}

#[repr(C)]
pub struct Segment {
    index: i32,
    length: i32,
}

#[repr(C)]
#[derive(Clone, Copy, Default)]
pub struct Rect {
    x: i32,
    y: i32,
    width: i32,
    height: i32,
}

#[repr(C)]
pub struct Cell {
    row: i32,
    column: i32,
    rowspan: i32,
    colspan: i32,
}

#[no_mangle]
pub extern "C" fn iv_article_selection_compare(a: Position, b: Position) -> i32 {
    a.cmp(&b) as i32
}

#[no_mangle]
pub extern "C" fn iv_article_selection_normalize(mut selection: Selection) -> Selection {
    if selection.from.segment < 0 || selection.to.segment < 0 || selection.from == selection.to {
        let invalid = Position {
            segment: -1,
            offset: 0,
        };
        return Selection {
            from: invalid,
            to: invalid,
        };
    }
    if selection.from > selection.to {
        std::mem::swap(&mut selection.from, &mut selection.to);
    }
    selection
}

// Inputs and outputs belong to the caller. Each array is valid for its
// stated count, and the output does not alias any input.
unsafe fn input<'a, T>(data: *const T, count: usize) -> &'a [T] {
    if count == 0 {
        &[]
    } else {
        unsafe { std::slice::from_raw_parts(data, count) }
    }
}

#[no_mangle]
pub unsafe extern "C" fn iv_article_selection_intervals(
    selection: Selection,
    segments: *const Segment,
    count: usize,
    output: *mut Interval,
) {
    let Selection { from, to } = iv_article_selection_normalize(selection);
    for (offset, &Segment { index, length }) in unsafe { input(segments, count) }.iter().enumerate()
    {
        let interval = if from.segment < 0 || index < from.segment || index > to.segment {
            Interval { from: 0, till: 0 }
        } else {
            iv_article_selection_trim(
                Interval {
                    from: if index == from.segment {
                        from.offset
                    } else {
                        0
                    },
                    till: if index == to.segment {
                        to.offset
                    } else {
                        length
                    },
                },
                length,
            )
        };
        unsafe { output.add(offset).write(interval) };
    }
}

#[no_mangle]
pub extern "C" fn iv_article_selection_trim(range: Interval, length: i32) -> Interval {
    let length = length.max(0);
    Interval {
        from: range.from.clamp(0, length),
        till: range.till.clamp(0, length),
    }
}

#[no_mangle]
pub extern "C" fn iv_article_selection_clip(rect: Rect, clip: Rect) -> Rect {
    if rect.width <= 0 || rect.height <= 0 || clip.width <= 0 || clip.height <= 0 {
        return Rect::default();
    }
    let left = rect.x.max(clip.x);
    let right =
        (i64::from(rect.x) + i64::from(rect.width)).min(i64::from(clip.x) + i64::from(clip.width));
    Rect {
        x: left,
        width: (right - i64::from(left)).max(0) as i32,
        ..rect
    }
}

#[no_mangle]
pub unsafe extern "C" fn iv_article_selection_code_range(
    text: *const u16,
    count: usize,
    range: Interval,
) -> Interval {
    let mut position = 0i64;
    let mut column = 0i64;
    let mut result = Interval { from: 0, till: 0 };
    for (index, &unit) in unsafe { input(text, count) }.iter().enumerate() {
        let width = if unit == 9 { 4 - column % 4 } else { 1 };
        if i64::from(range.till) <= position {
            break;
        }
        if i64::from(range.from) < position + width {
            if result.till == 0 {
                result.from = index as i32;
            }
            result.till = index as i32 + 1;
        }
        position += width;
        // Mirrors Ui::Text::IsNewline for the displayed code column.
        column = if unit == 10 || unit == 156 {
            0
        } else {
            column + width
        };
    }
    result
}

// Slot identifiers are one-based indices into the input; zero emits no cell.
// The caller clips both intervals and allocates one slot per selected position.
#[no_mangle]
pub unsafe extern "C" fn iv_article_selection_table_copy(
    rows: i32,
    columns: i32,
    cells: *const Cell,
    count: usize,
    row_bounds: Interval,
    column_bounds: Interval,
    whole: u8,
    output: *mut usize,
) -> Rect {
    let whole = whole != 0;
    let axis = |start: i32, extent: i32, limit: i32| {
        let end = i64::from(start) + i64::from(extent);
        start.clamp(0, limit)..end.clamp(0, i64::from(limit)) as i32
    };
    let selected_rows = row_bounds.from..row_bounds.till;
    let selected_columns = column_bounds.from..column_bounds.till;
    let height = (selected_rows.end - selected_rows.start).max(0);
    let width = (selected_columns.end - selected_columns.start).max(0);
    if width != 0 && height != 0 {
        let size = height as usize * width as usize;
        // Initialize before forming a slice, even if the caller passed uninitialized storage.
        unsafe { output.write_bytes(0, size) };
        let slots = unsafe { std::slice::from_raw_parts_mut(output, size) };
        for (index, cell) in unsafe { input(cells, count) }.iter().enumerate() {
            let rows = axis(cell.row, cell.rowspan, rows);
            let columns = axis(cell.column, cell.colspan, columns);
            for row in rows.start.max(selected_rows.start)..rows.end.min(selected_rows.end) {
                for column in
                    columns.start.max(selected_columns.start)..columns.end.min(selected_columns.end)
                {
                    let slot = (row - selected_rows.start) as usize * width as usize
                        + (column - selected_columns.start) as usize;
                    // Later cells overwrite both covered slots and origin slots.
                    slots[slot] = if !whole || (row == cell.row && column == cell.column) {
                        index + 1
                    } else {
                        0
                    };
                }
            }
        }
        if !whole {
            let mut seen = vec![false; count + 1];
            for slot in slots {
                if std::mem::replace(&mut seen[*slot], true) {
                    *slot = 0;
                }
            }
        }
    }
    Rect {
        width,
        height,
        ..Rect::default()
    }
}
