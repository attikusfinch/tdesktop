use crate::emoji_grid::td_emoji_grid_contains_y;

#[repr(C)]
pub struct Section {
    rows_top: i32,
    rows_bottom: i32,
    rows_count: i32,
}

#[no_mangle]
pub extern "C" fn td_sticker_grid_section(
    top: i32,
    header: i32,
    count: i32,
    columns: i32,
    row_height: i32,
    featured: bool,
    featured_skip: i32,
    empty_group_height: i32,
) -> Section {
    let rows_top = top + header;
    let (rows_count, height) = if featured {
        (1, row_height + featured_skip)
    } else if count == 0 {
        (0, empty_group_height)
    } else {
        let rows = count / columns + i32::from(count % columns != 0);
        (rows, rows * row_height)
    };
    Section {
        rows_top,
        rows_bottom: rows_top + height,
        rows_count,
    }
}

#[no_mangle]
pub extern "C" fn td_sticker_grid_relative_x(x: i32, width: i32, rtl: bool, left: i32) -> i32 {
    // Pointer coordinates use width - x, unlike mirrored paint rectangles.
    (if rtl { width - x } else { x }) - left
}

#[repr(C)]
pub struct Hit {
    index: i32,
    over_delete: bool,
}

#[no_mangle]
pub extern "C" fn td_sticker_grid_hit(
    x: i32,
    y: i32,
    rows_top: i32,
    rows_bottom: i32,
    columns: i32,
    cell_width: i32,
    cell_height: i32,
    count: i32,
    delete_width: i32,
    delete_height: i32,
) -> Hit {
    if x < 0 || !td_emoji_grid_contains_y(y, rows_top, rows_bottom) {
        return Hit {
            index: -1,
            over_delete: false,
        };
    }
    let y = y - rows_top;
    // The index can wrap into the next row when x is beyond the last column.
    // Featured hits also include the trailing skip.
    let index = (y / cell_height) * columns + x / cell_width;
    Hit {
        index: if index >= 0 && index < count {
            index
        } else {
            -1
        },
        over_delete: x % cell_width >= cell_width - delete_width && y % cell_height < delete_height,
    }
}
