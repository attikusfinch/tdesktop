#[repr(C)]
pub struct Transition {
    body: i32,
    direction: i32,
    image_changed: bool,
    body_changed: bool,
    stop_bar: bool,
    move_bar: bool,
}

const FULL: i32 = 0;
const TEXT: i32 = 1;
const NONE: i32 = 2;

fn much_different(same: usize, old_length: usize, new_length: usize) -> bool {
    same * 2 < old_length || same * 2 < new_length
}

#[no_mangle]
pub extern "C" fn tdesktop_message_bar_transition(
    current_body: i32,
    from_index: i32,
    to_index: i32,
    count_changed: bool,
    title_changed: bool,
    text_changed: bool,
    preview_changed: bool,
    preview_presence_changed: bool,
    same: usize,
    old_length: usize,
    new_length: usize,
) -> Transition {
    let index_changed = from_index != to_index;
    let changed = text_changed || title_changed || index_changed || count_changed;
    let body = if current_body == FULL
        || much_different(same, old_length, new_length)
        || (old_length == 0 && changed)
    {
        FULL
    } else if current_body == TEXT || changed {
        TEXT
    } else {
        NONE
    };
    let direction = match to_index.cmp(&from_index) {
        core::cmp::Ordering::Greater => 1,
        core::cmp::Ordering::Less => -1,
        core::cmp::Ordering::Equal => 0,
    };
    Transition {
        body,
        direction,
        image_changed: preview_presence_changed,
        body_changed: changed || preview_changed,
        stop_bar: count_changed,
        move_bar: !count_changed && index_changed,
    }
}

#[no_mangle]
pub extern "C" fn tdesktop_message_bar_split_title(
    same: usize,
    old_length: usize,
    new_length: usize,
) -> bool {
    !much_different(same, old_length, new_length) && (same != old_length || same != new_length)
}

#[repr(C)]
pub struct Rect {
    x: i32,
    y: i32,
    width: i32,
    height: i32,
}

#[no_mangle]
pub extern "C" fn tdesktop_message_bar_center(extent: i32, size: i32) -> i32 {
    (extent - size) / 2
}

#[no_mangle]
pub extern "C" fn tdesktop_message_bar_image_rect(skip: i32, height: i32, preview: i32) -> Rect {
    Rect {
        x: skip + skip,
        y: tdesktop_message_bar_center(height, preview),
        width: preview,
        height: preview,
    }
}

#[no_mangle]
pub extern "C" fn tdesktop_message_bar_body_rect(
    width: i32,
    height: i32,
    skip: i32,
    preview: i32,
    top: i32,
    right: i32,
    with_image: bool,
    margins: Rect,
) -> Rect {
    let left = skip + skip + if with_image { preview + skip } else { 0 };
    Rect {
        x: left + margins.x,
        y: top + margins.y,
        width: width - left - right - margins.x - margins.width,
        height: height - 2 * top - margins.y - margins.height,
    }
}

#[no_mangle]
pub extern "C" fn tdesktop_message_bar_title_rect(
    body: Rect,
    height: i32,
    left: i32,
    right: i32,
) -> Rect {
    Rect {
        x: body.x + left,
        y: body.y,
        width: right - left,
        height,
    }
}

#[no_mangle]
pub extern "C" fn tdesktop_message_bar_text_rect(body: Rect, title_height: i32) -> Rect {
    Rect {
        y: body.y + title_height,
        height: body.height - title_height,
        ..body
    }
}

#[repr(C)]
pub struct BarState {
    scroll: f64,
    size: f64,
    skip: f64,
    offset: f64,
}

#[no_mangle]
pub extern "C" fn tdesktop_message_bar_state(
    index: i32,
    count: i32,
    line: i32,
    height: i32,
) -> BarState {
    let shown_count = count.min(4);
    let dividers = (shown_count - 1) * line;
    let size = f64::from(height - dividers) / f64::from(shown_count);
    let full_height = f64::from(count) * size + f64::from((count - 1) * line);
    let offset = f64::from(index) * (size + f64::from(line));
    let scroll = if count < 5 || index < 2 {
        0.0
    } else if index >= count - 2 {
        full_height - f64::from(height)
    } else {
        offset - (f64::from(height) - size) / 2.0
    };
    BarState {
        scroll,
        size,
        skip: f64::from(line),
        offset,
    }
}

#[repr(C)]
pub struct BarWindow {
    active_from: f64,
    active_till: f64,
    single: f64,
    from: i32,
    till: i32,
    full_height: i32,
}

#[no_mangle]
pub extern "C" fn tdesktop_message_bar_window(
    state: BarState,
    scroll: f64,
    offset: f64,
    count: i32,
    height: i32,
    bar_skip: i32,
) -> BarWindow {
    let active_from = offset - scroll;
    let single = state.size + state.skip;
    BarWindow {
        active_from,
        active_till: active_from + state.size,
        single,
        from: ((scroll - f64::from(bar_skip)).max(0.0) / single).floor() as i32,
        till: ((((scroll + f64::from(height) + f64::from(bar_skip)) / single).floor() as i32) + 1)
            .min(count),
        full_height: bar_skip + height + bar_skip,
    }
}

#[repr(C)]
pub struct BarSegment {
    top: f64,
    part_from: f64,
    part_till: f64,
    active: bool,
    overlay: bool,
}

#[no_mangle]
pub extern "C" fn tdesktop_message_bar_segment(
    window: BarWindow,
    index: i32,
    scroll: f64,
    size: f64,
    line: i32,
) -> BarSegment {
    let top = f64::from(index) * window.single - scroll;
    let bottom = top + size;
    let active = top == window.active_from;
    let overlay = !(active
        || bottom - f64::from(line) <= window.active_from
        || top + f64::from(line) >= window.active_till);
    BarSegment {
        top,
        part_from: top.max(window.active_from),
        part_till: bottom.min(window.active_till),
        active,
        overlay,
    }
}

#[no_mangle]
pub extern "C" fn tdesktop_message_bar_gradient_size(segment_size: f64) -> i32 {
    (segment_size * 2.5).ceil() as i32
}
