// Private ABI shared with attach_album_preview_rust.h.
#[repr(i32)]
pub enum PressAction {
    CancelTimer,
    StartDrag,
    StartTimer,
    KeepTimer,
}

#[repr(C)]
pub struct Row {
    bottom: i32,
    next: i32,
    hit: bool,
}

#[repr(C)]
pub struct PaintRange {
    from: i32,
    till: i32,
    top: i32,
}

#[no_mangle]
pub unsafe extern "C" fn tg_album_preview_default_order(order: *mut i32, count: usize) {
    for index in 0..count {
        unsafe { order.add(index).write(index as i32) };
    }
}

#[no_mangle]
pub unsafe extern "C" fn tg_album_preview_order_index(
    order: *const i32,
    count: usize,
    index: i32,
) -> i32 {
    for slot in 0..count {
        if unsafe { *order.add(slot) } == index {
            return slot as i32;
        }
    }
    -1
}

#[no_mangle]
pub unsafe extern "C" fn tg_album_preview_move(order: *mut i32, count: usize, from: i32, to: i32) {
    debug_assert!(from >= 0 && to >= 0 && (from.max(to) as usize) < count);
    let first = from.min(to) as usize;
    let len = from.abs_diff(to) as usize + 1;
    // C++ passes two valid slots in its exclusively borrowed order vector.
    let span = unsafe { std::slice::from_raw_parts_mut(order.add(first), len) };
    if from < to {
        span.rotate_left(1);
    } else {
        span.rotate_right(1);
    }
}

#[no_mangle]
pub extern "C" fn tg_album_preview_select(selection_mode: bool, control: bool) -> bool {
    selection_mode || control
}

#[no_mangle]
pub extern "C" fn tg_album_preview_press(
    album: bool,
    left: bool,
    body: bool,
    modify: bool,
) -> PressAction {
    if !album || !left {
        PressAction::CancelTimer
    } else if body {
        PressAction::StartDrag
    } else if modify {
        PressAction::StartTimer
    } else {
        PressAction::KeepTimer
    }
}

#[no_mangle]
pub extern "C" fn tg_album_preview_release(left: bool, same: bool) -> bool {
    left && same
}

#[no_mangle]
pub extern "C" fn tg_album_preview_nearest(
    count: usize,
    dragged: usize,
    context: *const std::ffi::c_void,
    distance: extern "C" fn(*const std::ffi::c_void, usize) -> i32,
) -> usize {
    let mut nearest = dragged;
    let mut best = distance(context, dragged);
    for index in 0..count {
        let candidate = distance(context, index);
        if candidate < best {
            best = candidate;
            nearest = index;
        }
    }
    nearest
}

#[no_mangle]
pub extern "C" fn tg_album_preview_drop(closest: i32, dragged: i32, point_after: bool) -> i32 {
    if closest < dragged && point_after {
        closest + 1
    } else if closest > dragged && !point_after {
        closest - 1
    } else {
        closest
    }
}

#[no_mangle]
pub extern "C" fn tg_album_preview_neighbor(suggested: i32, dragged: i32, last: i32) -> i32 {
    if suggested < dragged && suggested > 0 {
        suggested - 1
    } else if suggested > dragged && suggested < last {
        suggested + 1
    } else {
        -1
    }
}

#[no_mangle]
pub extern "C" fn tg_album_preview_direction(suggested: i32, dragged: i32) -> i32 {
    (dragged - suggested).signum()
}

#[no_mangle]
pub extern "C" fn tg_album_preview_row(top: i32, height: i32, skip: i32, y: i32) -> Row {
    let bottom = top + height;
    Row {
        bottom,
        next: bottom + skip,
        hit: y > top && y < bottom,
    }
}

#[no_mangle]
pub extern "C" fn tg_album_preview_list_height(next: i32, skip: i32) -> i32 {
    next - skip
}

#[no_mangle]
pub extern "C" fn tg_album_preview_paint_range(
    y: i32,
    height: i32,
    stride: i32,
    count: i32,
) -> PaintRange {
    let from = (y / stride).clamp(0, count);
    let till = ((y + height + stride - 1) / stride).clamp(0, count);
    PaintRange {
        from,
        till,
        top: from * stride,
    }
}
