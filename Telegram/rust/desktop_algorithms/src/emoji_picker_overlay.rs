use crate::emoji_grid::td_emoji_grid_contains_y;
use std::{ffi::c_void, slice};

type Emoji = *const c_void;

#[repr(C)]
pub struct Cells {
    columns: i32,
    item: i32,
    pitch: i32,
    top: i32,
}

#[repr(C)]
pub struct Point {
    x: i32,
    y: i32,
}

#[no_mangle]
pub extern "C" fn td_emoji_overlay_cells(
    width: i32,
    height: i32,
    item: i32,
    skip: i32,
    strip: bool,
) -> Cells {
    let pitch = item + skip;
    let columns = if strip && (width <= 0 || item <= 0) {
        0
    } else {
        ((width + skip) / pitch).max(1)
    };
    Cells {
        columns,
        item,
        pitch,
        top: if strip { (height - item) / 2 } else { 0 },
    }
}

#[no_mangle]
pub extern "C" fn td_emoji_overlay_cell_origin(cells: &Cells, index: i32) -> Point {
    Point {
        x: (index % cells.columns) * cells.pitch,
        y: cells.top + (index / cells.columns) * cells.pitch,
    }
}

#[no_mangle]
pub extern "C" fn td_emoji_overlay_grid_height(cells: &Cells, count: i32) -> i32 {
    if count == 0 {
        0
    } else {
        td_emoji_overlay_cell_origin(cells, count - 1).y + cells.item
    }
}

#[no_mangle]
pub extern "C" fn td_emoji_overlay_hit(cells: &Cells, count: i32, x: i32, y: i32) -> i32 {
    if count == 0 || x < 0 || y < cells.top {
        return -1;
    }
    let y = i64::from(y) - i64::from(cells.top);
    let pitch = i64::from(cells.pitch);
    let column = x / cells.pitch;
    let index = (y / pitch) * i64::from(cells.columns) + i64::from(column);
    if column < cells.columns
        && index < i64::from(count)
        && x % cells.pitch < cells.item
        && td_emoji_grid_contains_y((y % pitch) as i32, 0, cells.item)
    {
        index as i32
    } else {
        -1
    }
}

#[no_mangle]
pub extern "C" fn td_emoji_overlay_activate(pressed: i32, released: i32, count: i32) -> bool {
    pressed == released && pressed >= 0 && pressed < count
}

unsafe fn emojis<'a>(data: *const Emoji, count: usize) -> &'a [Emoji] {
    if count == 0 {
        &[]
    } else {
        // The caller keeps these vector elements alive for the call.
        unsafe { slice::from_raw_parts(data, count) }
    }
}

#[no_mangle]
pub unsafe extern "C" fn td_emoji_overlay_strip_order(
    selected: *const Emoji,
    selected_count: usize,
    recent: *const Emoji,
    recent_count: usize,
    output: *mut Emoji,
    capacity: usize,
) -> usize {
    if capacity == 0 {
        return 0;
    }
    let selected = unsafe { emojis(selected, selected_count) };
    let recent = unsafe { emojis(recent, recent_count) };
    // Output is a separate vector with capacity initialized elements.
    let output = unsafe { slice::from_raw_parts_mut(output, capacity) };
    let order = selected
        .iter()
        .chain(recent.iter().filter(|emoji| !selected.contains(emoji)));
    let mut count = 0;
    for (target, emoji) in output.iter_mut().zip(order) {
        *target = *emoji;
        count += 1;
    }
    count
}

#[no_mangle]
pub unsafe extern "C" fn td_emoji_overlay_selection(
    selected: *const Emoji,
    count: usize,
    emoji: Emoji,
    limit: i32,
) -> i32 {
    if emoji.is_null() {
        return -2;
    }
    let selected = unsafe { emojis(selected, count) };
    if let Some(index) = selected.iter().position(|&entry| entry == emoji) {
        index as i32
    } else if limit > 0 && count as i32 >= limit {
        -2
    } else {
        -1
    }
}

#[repr(C)]
pub struct Heights {
    collapsed: i32,
    expanded: i32,
    total_collapsed: i32,
    total_expanded: i32,
}

#[no_mangle]
pub extern "C" fn td_emoji_overlay_heights(
    about: i32,
    strip: i32,
    padding_top: i32,
    padding_bottom: i32,
    expansion: i32,
    shadow_top: i32,
    shadow_bottom: i32,
    tail: i32,
) -> Heights {
    let collapsed = padding_top + about + strip + padding_bottom;
    let expanded = collapsed + expansion;
    let extra = shadow_top + shadow_bottom + tail;
    Heights {
        collapsed,
        expanded,
        total_collapsed: collapsed + extra,
        total_expanded: expanded + extra,
    }
}

#[repr(C)]
pub struct Rect {
    x: i32,
    y: i32,
    width: i32,
    height: i32,
}

#[no_mangle]
pub extern "C" fn td_emoji_overlay_bubble(
    width: i32,
    height: i32,
    left: i32,
    top: i32,
    right: i32,
    bottom: i32,
    tail: i32,
) -> Rect {
    Rect {
        x: left,
        y: top,
        width: width - left - right,
        height: height - top - bottom - tail,
    }
}

#[repr(C)]
pub struct Layout {
    strip_width: i32,
    button_x: i32,
    button_y: i32,
    search_top: i32,
    search_fits: bool,
    scroll_top: i32,
    scroll_height: i32,
    scroll_width: i32,
}

#[no_mangle]
pub extern "C" fn td_emoji_overlay_layout(
    content_left: i32,
    content_width: i32,
    strip_top: i32,
    strip_height: i32,
    button_size: i32,
    button_gap: i32,
    search_height: i32,
    search_skip: i32,
    shown_bottom: i32,
    pad_right: i32,
    pad_bottom: i32,
) -> Layout {
    let search_top = strip_top + strip_height;
    let scroll_top = search_top + search_height + search_skip;
    Layout {
        strip_width: content_width - button_size - button_gap,
        button_x: content_left + content_width - button_size,
        button_y: strip_top + (strip_height - button_size) / 2,
        search_top,
        search_fits: search_top + search_height + pad_bottom <= shown_bottom,
        scroll_top,
        scroll_height: (shown_bottom - scroll_top - pad_bottom).max(0),
        scroll_width: content_width + pad_right,
    }
}

#[no_mangle]
pub extern "C" fn td_emoji_overlay_empty_label_top(top: i32, height: i32, label: i32) -> i32 {
    top + (height - label) / 2
}

#[repr(i32)]
pub enum Escape {
    Forward,
    ClearSearch,
    Collapse,
}

#[no_mangle]
pub extern "C" fn td_emoji_overlay_escape(escape: bool, expanded: bool, searching: bool) -> Escape {
    if !escape || !expanded {
        Escape::Forward
    } else if searching {
        Escape::ClearSearch
    } else {
        Escape::Collapse
    }
}

#[no_mangle]
pub extern "C" fn td_emoji_overlay_collapse_after_pick(from_grid: bool, searching: bool) -> bool {
    from_grid && !searching
}

#[no_mangle]
pub extern "C" fn td_emoji_overlay_change_expansion(
    allowed: bool,
    current: bool,
    target: bool,
) -> bool {
    allowed && current != target
}
