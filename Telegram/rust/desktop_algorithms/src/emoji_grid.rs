#[repr(C)]
pub struct Section {
    rows_count: i32,
    rows_top: i32,
    rows_bottom: i32,
    collapsed: bool,
}

#[no_mangle]
pub extern "C" fn td_emoji_grid_section(
    count: i32,
    top: i32,
    header: i32,
    columns: i32,
    row_height: i32,
    collapsed_rows: i32,
    expanded: bool,
    can_remove: bool,
    premium_required: bool,
) -> Section {
    let collapsed =
        !expanded && (!can_remove || premium_required) && count > columns * collapsed_rows;
    let rows_count = if collapsed {
        collapsed_rows
    } else {
        (count + columns - 1) / columns
    };
    let rows_top = top + header;
    Section {
        rows_count,
        rows_top,
        rows_bottom: rows_top + rows_count * row_height,
        collapsed,
    }
}

#[no_mangle]
pub extern "C" fn td_emoji_grid_section_at_offset(y: i32, rows_bottom: i32, last: bool) -> bool {
    y < rows_bottom || last
}

#[repr(i32)]
pub enum PaintSection {
    Skip,
    Stop,
    Header,
    Rows,
}

#[no_mangle]
pub extern "C" fn td_emoji_grid_paint_section(
    clip_top: i32,
    clip_bottom: i32,
    top: i32,
    rows_top: i32,
    rows_bottom: i32,
) -> PaintSection {
    if clip_top >= rows_bottom {
        PaintSection::Skip
    } else if clip_bottom <= top {
        PaintSection::Stop
    } else if clip_bottom <= rows_top {
        PaintSection::Header
    } else {
        PaintSection::Rows
    }
}

#[no_mangle]
pub extern "C" fn td_emoji_grid_rows_outside(
    visible_top: i32,
    visible_bottom: i32,
    rows_top: i32,
    rows_bottom: i32,
) -> bool {
    rows_bottom <= visible_top || rows_top >= visible_bottom
}

#[no_mangle]
pub extern "C" fn td_emoji_grid_contains_y(y: i32, top: i32, bottom: i32) -> bool {
    y >= top && y < bottom
}

#[no_mangle]
pub extern "C" fn td_emoji_grid_set_hit(
    section: i32,
    static_count: i32,
    open_sets: bool,
    search: bool,
    full: bool,
) -> bool {
    open_sets
        && if search {
            section > 0
        } else {
            section >= static_count && full
        }
}

#[no_mangle]
pub extern "C" fn td_emoji_grid_emoji_hit(
    x: i32,
    y: i32,
    width: i32,
    rtl: bool,
    left: i32,
    rows_top: i32,
    rows_bottom: i32,
    columns: i32,
    cell_width: i32,
    cell_height: i32,
    count: i32,
) -> i32 {
    if !td_emoji_grid_contains_y(y, rows_top, rows_bottom) {
        return -1;
    }
    let x = (if rtl { width - x } else { x }) - left;
    if x < 0 || x >= columns * cell_width {
        return -1;
    }
    let index = ((y - rows_top) / cell_height) * columns + x / cell_width;
    if index < count {
        index
    } else {
        -1
    }
}

#[repr(C)]
pub struct Range {
    from: i32,
    till: i32,
}

#[no_mangle]
pub extern "C" fn td_picker_grid_range(
    top: i32,
    bottom: i32,
    size: i32,
    count: i32,
    reverse: bool,
) -> Range {
    let from = (top / size).clamp(0, count);
    let till = ((bottom + size - 1) / size).clamp(0, count);
    if reverse {
        Range {
            from: count - till,
            till: count - from,
        }
    } else {
        Range { from, till }
    }
}
