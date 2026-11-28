use std::ffi::c_void;

const NONE: u8 = 0;
const TAIL: u8 = 1;
const SMALL: u8 = 2;
const LARGE: u8 = 3;

#[repr(C)]
#[derive(Clone, Copy)]
pub struct Rect {
    x: i32,
    y: i32,
    width: i32,
    height: i32,
}

#[repr(C)]
pub struct Radii {
    small: i32,
    large: i32,
}

#[repr(C)]
pub struct Shape {
    rect: Rect,
    shadow_height: i32,
    tail_shift_x: i32,
    tail_shift_y: i32,
    corners: [u8; 4],
    shadowed: bool,
}

#[repr(i32)]
pub enum Paint {
    Background,
    Shadow,
    Corner,
    Tail,
}

#[repr(i32)]
pub enum Part {
    Bubble,
    TopStrip,
    BottomStrip,
}

#[repr(C)]
pub struct Interval {
    top: i32,
    height: i32,
}

type ReadRadii = extern "C" fn() -> Radii;
type PaintShape = extern "C" fn(*mut c_void, Paint, Rect, i32, u8) -> i32;
type ReadInterval = extern "C" fn(*mut c_void, usize) -> Interval;
type PaintPart = extern "C" fn(*mut c_void, Part, Rect, bool, bool, bool);

#[no_mangle]
pub extern "C" fn td_message_bubble_pattern(
    selected: bool,
    outgoing: bool,
    has_pattern: bool,
    has_viewport: bool,
    has_pixmap: bool,
) -> bool {
    !selected && outgoing && has_pattern && has_viewport && has_pixmap
}

#[no_mangle]
pub extern "C" fn td_message_bubble_right_tail(bottom_right: u8) -> bool {
    bottom_right == TAIL
}

#[no_mangle]
pub extern "C" fn td_message_bubble_shape(
    shape: Shape,
    context: *mut c_void,
    read_radii: ReadRadii,
    paint: PaintShape,
) {
    let rect = shape.rect;
    let emit = |kind, x, y, width, height, index, corner| {
        paint(
            context,
            kind,
            Rect {
                x,
                y,
                width,
                height,
            },
            index,
            corner,
        )
    };
    let fill = |x, y, width, height| emit(Paint::Background, x, y, width, height, 0, NONE);
    if shape.corners == [NONE; 4] {
        paint(context, Paint::Background, rect, 0, NONE);
        return;
    }

    let radii = read_radii();
    let radius = |corner| match corner {
        LARGE => radii.large,
        SMALL => radii.small,
        _ => 0,
    };
    let [tl, tr, bl, br] = shape.corners.map(radius);
    let top = tl.max(tr);
    let bottom = bl.max(br);
    let right = rect.x + rect.width;
    let end = rect.y + rect.height;
    let band = |index: usize, left: i32, right_radius: i32, height: i32, lower: bool| {
        if height == 0 {
            return;
        }
        let y = if lower { end - height } else { rect.y };
        let corner = |index: usize, x, size| {
            if size != 0 {
                let corner_y = if lower { end - size } else { y };
                emit(
                    Paint::Corner,
                    x,
                    corner_y,
                    0,
                    0,
                    index as i32,
                    shape.corners[index],
                );
                if height != size {
                    fill(x, if lower { y } else { y + size }, size, height - size);
                }
            }
        };
        corner(index, rect.x, left);
        let width = rect.width - left - right_radius;
        if width > 0 {
            fill(rect.x + left, y, width, height);
        }
        corner(index + 1, right - right_radius, right_radius);
    };
    band(0, tl, tr, top, false);
    let middle = rect.height - top - bottom;
    if middle > 0 {
        fill(rect.x, rect.y + top, rect.width, middle);
    }
    band(2, bl, br, bottom, true);

    let tail = |index: usize, x| {
        if shape.corners[index] == TAIL {
            emit(
                Paint::Tail,
                x - shape.tail_shift_x,
                end - shape.tail_shift_y,
                0,
                0,
                index as i32,
                TAIL,
            )
        } else {
            0
        }
    };
    let left_tail = tail(2, rect.x);
    let right_tail = tail(3, right);
    if shape.shadowed {
        let x = rect.x + bl - left_tail;
        let width = right - br + right_tail - x;
        if width > 0 {
            emit(Paint::Shadow, x, end, width, shape.shadow_height, 0, NONE);
        }
    }
}

#[no_mangle]
pub extern "C" fn td_message_bubble_parts(
    rect: Rect,
    count: usize,
    gaps: bool,
    selected: bool,
    strip_height: i32,
    context: *mut c_void,
    read: ReadInterval,
    paint: PaintPart,
) {
    let bottom = rect.y + rect.height;
    let emit = |kind, y, height, selected, from_top, till_bottom| {
        paint(
            context,
            kind,
            Rect { y, height, ..rect },
            selected,
            from_top,
            till_bottom,
        );
    };
    let mut from = rect.y;
    for index in 0..count {
        let interval = read(context, index);
        let end = interval.top + interval.height;
        if interval.top > from {
            emit(
                Part::Bubble,
                from,
                interval.top - from,
                gaps && selected,
                from <= rect.y,
                false,
            );
            if gaps {
                emit(Part::BottomStrip, interval.top, 0, selected, false, false);
            }
        }
        if gaps {
            if end < bottom {
                emit(
                    Part::TopStrip,
                    end - strip_height,
                    0,
                    selected,
                    false,
                    false,
                );
            }
        } else {
            emit(
                Part::Bubble,
                interval.top,
                interval.height,
                true,
                interval.top <= rect.y,
                end >= bottom,
            );
        }
        from = end;
    }
    if from < bottom {
        emit(
            Part::Bubble,
            from,
            bottom - from,
            gaps && selected,
            false,
            true,
        );
    }
}
