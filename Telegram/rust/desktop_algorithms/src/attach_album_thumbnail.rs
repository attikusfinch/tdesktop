#[repr(C)]
#[derive(Clone, Copy)]
pub struct Rect {
    x: i32,
    y: i32,
    width: i32,
    height: i32,
}

#[repr(C)]
#[derive(Clone, Copy)]
pub struct Size {
    width: i32,
    height: i32,
}

#[repr(C)]
pub struct Frame {
    source: Rect,
    left: i32,
    top: i32,
    right: i32,
    bottom: i32,
}

#[repr(i32)]
pub enum Action {
    None,
    Edit,
    Delete,
    Modify,
}

#[repr(i32)]
pub enum Orientation {
    Hidden,
    Horizontal,
    Vertical,
}

#[no_mangle]
pub extern "C" fn tdesktop_attach_album_selectable(
    sticker: bool,
    archive: bool,
    has_path: bool,
) -> bool {
    !sticker && !archive && has_path
}

#[no_mangle]
pub extern "C" fn tdesktop_attach_album_can_modify(
    sticker: bool,
    photo: bool,
    allowed: bool,
) -> bool {
    !sticker && (photo || allowed)
}

#[no_mangle]
pub extern "C" fn tdesktop_attach_album_shrink_size(radius: i32) -> i32 {
    (f64::from(radius) / 1.4).ceil() as i32
}

#[no_mangle]
pub extern "C" fn tdesktop_attach_album_file_thumb(width: i32, height: i32, ideal: i32) -> Size {
    if width > height {
        Size {
            width: width * ideal / height,
            height: ideal,
        }
    } else {
        Size {
            width: ideal,
            height: height * ideal / width,
        }
    }
}

#[no_mangle]
pub extern "C" fn tdesktop_attach_album_center_x(x: i32, outer: i32, inner: i32) -> i32 {
    x + (outer - inner) / 2
}

#[no_mangle]
pub extern "C" fn tdesktop_attach_album_center_square(rect: Rect, size: i32) -> Rect {
    Rect {
        x: tdesktop_attach_album_center_x(rect.x, rect.width, size),
        y: tdesktop_attach_album_center_x(rect.y, rect.height, size),
        width: size,
        height: size,
    }
}

#[no_mangle]
pub extern "C" fn tdesktop_attach_album_action_hit(
    can_modify: bool,
    modify_hit: bool,
    buttons_hit: bool,
) -> bool {
    if can_modify {
        modify_hit
    } else {
        buttons_hit
    }
}

#[no_mangle]
pub extern "C" fn tdesktop_attach_album_action(
    can_modify: bool,
    modify_hit: bool,
    buttons_hit: bool,
    vertical: bool,
    x: i32,
    y: i32,
    center_x: i32,
    center_y: i32,
) -> Action {
    let before_center = if vertical { y < center_y } else { x < center_x };
    if !tdesktop_attach_album_action_hit(can_modify, modify_hit, buttons_hit) {
        Action::None
    } else if can_modify && !buttons_hit {
        Action::Modify
    } else if before_center {
        Action::Edit
    } else {
        Action::Delete
    }
}

#[no_mangle]
pub extern "C" fn tdesktop_attach_album_distance(cx: i32, cy: i32, x: i32, y: i32) -> i32 {
    let dx = cx.wrapping_sub(x);
    let dy = cy.wrapping_sub(y);
    dx.wrapping_mul(dx).wrapping_add(dy.wrapping_mul(dy))
}

#[no_mangle]
pub extern "C" fn tdesktop_attach_album_is_after(x: i32, center_x: i32) -> bool {
    x > center_x
}

#[no_mangle]
pub extern "C" fn tdesktop_attach_album_move_changed(previous: f64, next: f64) -> bool {
    previous != next
}

#[no_mangle]
pub extern "C" fn tdesktop_attach_album_real_geometry(
    rect: Rect,
    x: i32,
    y: i32,
    move_value: f64,
    shrink: i32,
) -> Rect {
    Rect {
        x: rect.x + x + (move_value * f64::from(shrink)).round() as i32,
        y: rect.y + y,
        ..rect
    }
}

#[no_mangle]
pub extern "C" fn tdesktop_attach_album_interpolate(from: i32, to: i32, progress: f64) -> i32 {
    (f64::from(from) + f64::from(to - from) * progress).round() as i32
}

#[no_mangle]
pub extern "C" fn tdesktop_attach_album_current_geometry(
    now: Rect,
    from: Rect,
    has_from: bool,
    progress: f64,
) -> Rect {
    if has_from && progress < 1.0 {
        Rect {
            x: tdesktop_attach_album_interpolate(from.x, now.x, progress),
            y: tdesktop_attach_album_interpolate(from.y, now.y, progress),
            width: tdesktop_attach_album_interpolate(from.width, now.width, progress),
            height: tdesktop_attach_album_interpolate(from.height, now.height, progress),
        }
    } else {
        now
    }
}

#[no_mangle]
pub extern "C" fn tdesktop_attach_album_orientation(outer: Size, minimum: Size) -> Orientation {
    if minimum.width <= outer.width {
        Orientation::Horizontal
    } else if minimum.height <= outer.height {
        Orientation::Vertical
    } else {
        Orientation::Hidden
    }
}

#[no_mangle]
pub extern "C" fn tdesktop_attach_album_button_position(
    rect: Rect,
    group: Size,
    right: i32,
    top: i32,
) -> Rect {
    let x = if group.width + right * 2 > rect.width {
        (rect.width - group.width) / 2
    } else {
        rect.width - right - group.width
    };
    let y = if group.height + top * 2 > rect.height {
        (rect.height - group.height) / 2
    } else {
        top
    };
    Rect {
        x: rect.x + x,
        y: rect.y + y,
        width: group.width,
        height: group.height,
    }
}

#[no_mangle]
pub extern "C" fn tdesktop_attach_album_frame(
    full: Size,
    preview: Size,
    canvas: Size,
    target: Size,
) -> Frame {
    let mut frame = Frame {
        source: Rect {
            x: 0,
            y: 0,
            width: full.width,
            height: full.height,
        },
        left: 0,
        top: 0,
        right: 0,
        bottom: 0,
    };
    let fit = |preview, to, canvas| {
        (f64::from(preview) * (f64::from(to) / f64::from(canvas))).round() as i32
    };
    let horizontal_padding = || target.width - fit(preview.width, target.width, canvas.width);
    let vertical_padding = || target.height - fit(preview.height, target.height, canvas.height);
    let (horizontal, vertical) = if preview.width < canvas.width && preview.height < canvas.height {
        (horizontal_padding(), vertical_padding())
    } else if preview.width.wrapping_mul(canvas.height) > preview.height.wrapping_mul(canvas.width)
    {
        let (take_width, padding) = if preview.height >= canvas.height {
            (
                preview.width.wrapping_mul(canvas.height) / preview.height,
                0,
            )
        } else {
            (preview.width, vertical_padding())
        };
        let use_width = full.width.wrapping_mul(canvas.width) / take_width;
        frame.source.x = (full.width - use_width) / 2;
        frame.source.width = use_width;
        (0, padding)
    } else {
        let (take_height, padding) = if preview.width >= canvas.width {
            (preview.height.wrapping_mul(canvas.width) / preview.width, 0)
        } else {
            (preview.height, horizontal_padding())
        };
        let use_height = full.height.wrapping_mul(canvas.height) / take_height;
        frame.source.y = (full.height - use_height) / 2;
        frame.source.height = use_height;
        (padding, 0)
    };
    frame.left = horizontal / 2;
    frame.right = horizontal - frame.left;
    frame.top = vertical / 2;
    frame.bottom = vertical - frame.top;
    frame
}

#[no_mangle]
pub extern "C" fn tdesktop_attach_album_needs_frame(shrink: i32, move_progress: f64) -> bool {
    shrink > 0 || move_progress < 1.0
}

#[no_mangle]
pub extern "C" fn tdesktop_attach_album_cache_size(current: Size, from: Size) -> Size {
    Size {
        width: current.width.max(from.width),
        height: current.height.max(from.height),
    }
}
