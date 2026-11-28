#[repr(C)]
pub struct Size {
    width: i32,
    height: i32,
}

#[repr(C)]
pub struct Line {
    left: i32,
    width: i32,
    elided: bool,
}

#[repr(C)]
pub struct Widths {
    inner: i32,
    skip: i32,
    name: i32,
    hidden: bool,
    measure: bool,
}

#[repr(C)]
pub struct Paint {
    skip: i32,
    preview_x: i32,
    preview_y: i32,
    outer_width: i32,
    text_x: i32,
    text_y: i32,
    name_x: i32,
    name_y: i32,
    state_y: i32,
    lines: i32,
    draw_content: bool,
}

const NON_EXPANDED_LINES_LIMIT: i32 = 5;

#[no_mangle]
pub extern "C" fn tdesktop_reply_can_expand(expandable: bool, expanded: bool) -> bool {
    expandable && !expanded
}

#[no_mangle]
pub extern "C" fn tdesktop_reply_preview_skip(
    visible: bool,
    outline: i32,
    left: i32,
    size: i32,
    right: i32,
    padding: i32,
) -> i32 {
    if visible {
        outline + left + size + right - padding
    } else {
        0
    }
}

#[no_mangle]
pub extern "C" fn tdesktop_reply_widths(
    width: i32,
    maximum: i32,
    left: i32,
    right: i32,
    skip: i32,
    icons: i32,
    minimum_text: i32,
    multiline: bool,
) -> Widths {
    let inner = width - left - right;
    let narrow = width < maximum;
    let hidden = narrow && inner - skip < minimum_text;
    let skip = if hidden { 0 } else { skip };
    Widths {
        inner,
        skip,
        name: inner - skip - icons,
        hidden,
        measure: narrow && multiline,
    }
}

#[no_mangle]
pub extern "C" fn tdesktop_reply_line(
    available: i32,
    skip: i32,
    line: i32,
    multiline: bool,
    expanded: bool,
) -> Line {
    let left = if line == 0 { skip } else { 0 };
    Line {
        left,
        width: available - left,
        elided: !multiline || (!expanded && line >= NON_EXPANDED_LINES_LIMIT - 1),
    }
}

#[no_mangle]
pub extern "C" fn tdesktop_reply_name_wrap(measured: i32, font_height: i32) -> bool {
    measured > font_height
}

#[no_mangle]
pub extern "C" fn tdesktop_reply_first_skip(wrapped: bool, skip: i32) -> i32 {
    if wrapped {
        0
    } else {
        skip
    }
}

#[no_mangle]
pub extern "C" fn tdesktop_reply_text_size(
    width: i32,
    height: i32,
    adjustment: i32,
    limit: i32,
    minimum_height: i32,
    multiline: bool,
) -> Size {
    Size {
        width: if multiline { width } else { width.min(limit) } + adjustment,
        height: if multiline {
            height.max(minimum_height)
        } else {
            minimum_height
        },
    }
}

#[no_mangle]
pub extern "C" fn tdesktop_reply_max_width(name: i32, text: i32, skip: i32, icons: i32) -> i32 {
    (skip + name + icons).max(text)
}

#[no_mangle]
pub extern "C" fn tdesktop_reply_state_width(current: i32, phrase: i32, unavailable: bool) -> i32 {
    if unavailable {
        phrase
    } else {
        current.max(phrase)
    }
}

#[no_mangle]
pub extern "C" fn tdesktop_reply_height(
    top: i32,
    bottom: i32,
    name_height: i32,
    text_height: i32,
    wrapped: bool,
) -> i32 {
    top + name_height * if wrapped { 2 } else { 1 } + text_height + bottom
}

#[no_mangle]
pub extern "C" fn tdesktop_reply_paint(
    x: i32,
    y: i32,
    width: i32,
    left: i32,
    padding_top: i32,
    preview_left: i32,
    preview_top: i32,
    preview_size: i32,
    skip: i32,
    name_height: i32,
    state_height: i32,
    wrapped: bool,
    rtl: bool,
) -> Paint {
    let skip = if width <= left + skip { 0 } else { skip };
    let outer_width = width + 2 * x;
    let preview_x = x + preview_left;
    let text_x = x + left;
    let name_y = y + padding_top;
    let lines = if wrapped { 2 } else { 1 };
    Paint {
        skip,
        preview_x: if rtl {
            outer_width - preview_x - preview_size
        } else {
            preview_x
        },
        preview_y: y + preview_top,
        outer_width,
        text_x,
        text_y: name_y + name_height * lines,
        name_x: text_x + skip,
        name_y,
        state_y: name_y + state_height / 2,
        lines,
        draw_content: width > left,
    }
}
