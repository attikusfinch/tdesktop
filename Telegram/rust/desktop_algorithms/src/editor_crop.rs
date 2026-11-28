/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/

const TOP: i32 = 1;
const LEFT: i32 = 2;
const BOTTOM: i32 = 4;
const RIGHT: i32 = 8;
const MAX_CANVAS_RATIO: f64 = 2.0;

#[repr(C)]
pub struct Rect {
    x: f64,
    y: f64,
    width: f64,
    height: f64,
}

#[repr(C)]
pub struct Borders {
    left: i32,
    right: i32,
    top: i32,
    bottom: i32,
}

impl Rect {
    fn right(&self) -> f64 {
        self.x + self.width
    }

    fn bottom(&self) -> f64 {
        self.y + self.height
    }

    fn fit_inside(mut self, bounds: Rect) -> Rect {
        if bounds.width <= 0.0 || bounds.height <= 0.0 {
            return self;
        }
        self.width = min(self.width, bounds.width);
        self.height = min(self.height, bounds.height);
        if self.x < bounds.x {
            self.x = bounds.x;
        }
        if self.y < bounds.y {
            self.y = bounds.y;
        }
        if self.right() > bounds.right() {
            self.x = bounds.right() - self.width;
        }
        if self.bottom() > bounds.bottom() {
            self.y = bounds.bottom() - self.height;
        }
        self
    }
}

fn min(a: f64, b: f64) -> f64 {
    if b < a {
        b
    } else {
        a
    }
}

fn max(a: f64, b: f64) -> f64 {
    if a < b {
        b
    } else {
        a
    }
}

fn clamp_drag(value: i32, lower: i32, upper: i32) -> i32 {
    if value < lower {
        lower
    } else {
        value.min(upper)
    }
}

#[no_mangle]
pub extern "C" fn tdesktop_editor_crop_original(
    outer_width: i32,
    outer_height: i32,
    inner_width: i32,
    inner_height: i32,
) -> Rect {
    let (width, height) = if inner_width == 0 || inner_height == 0 {
        (outer_width, outer_height)
    } else {
        let width_at_height =
            i64::from(outer_height) * i64::from(inner_width) / i64::from(inner_height);
        if width_at_height <= i64::from(outer_width) {
            (width_at_height as i32, outer_height)
        } else {
            let height_at_width =
                i64::from(outer_width) * i64::from(inner_height) / i64::from(inner_width);
            (outer_width, height_at_width as i32)
        }
    };
    Rect {
        x: f64::from((outer_width - width) / 2),
        y: f64::from((outer_height - height) / 2),
        width: f64::from(width),
        height: f64::from(height),
    }
}

#[no_mangle]
pub extern "C" fn tdesktop_editor_crop_enlarge(mut crop: Rect, bounds: Rect, minimum: f64) -> Rect {
    crop.width = max(min(minimum, bounds.width), crop.width);
    crop.height = max(min(minimum, bounds.height), crop.height);
    crop.fit_inside(bounds)
}

#[no_mangle]
pub extern "C" fn tdesktop_editor_crop_fit_aspect(crop: Rect, bounds: Rect, ratio: f64) -> Rect {
    let mut width = bounds.width;
    let mut height = width / ratio;
    if height > bounds.height {
        height = bounds.height;
        width = height * ratio;
    }
    Rect {
        x: crop.x + crop.width / 2.0 - width / 2.0,
        y: crop.y + crop.height / 2.0 - height / 2.0,
        width,
        height,
    }
    .fit_inside(bounds)
}

#[no_mangle]
pub extern "C" fn tdesktop_editor_crop_expansion_limit(
    united: Rect,
    inner_width: f64,
    inner_height: f64,
) -> Rect {
    let max_width = inner_width * MAX_CANVAS_RATIO;
    let max_height = inner_height * MAX_CANVAS_RATIO;
    let x = min(united.right() - max_width, united.x);
    let y = min(united.bottom() - max_height, united.y);
    Rect {
        x,
        y,
        width: max(united.x + max_width, united.right()) - x,
        height: max(united.y + max_height, united.bottom()) - y,
    }
}

#[no_mangle]
pub extern "C" fn tdesktop_editor_crop_drag_borders(
    crop: Rect,
    bounds: Rect,
    edges: i32,
    keep_aspect: bool,
    ratio: f64,
) -> Borders {
    let mut borders = Borders {
        left: bounds.x as i32 - crop.x as i32,
        right: bounds.right() as i32 - crop.right() as i32,
        top: bounds.y as i32 - crop.y as i32,
        bottom: bounds.bottom() as i32 - crop.bottom() as i32,
    };
    if keep_aspect {
        let (x_sign, x_side) = if edges & LEFT != 0 {
            (-1.0, &mut borders.left)
        } else {
            (1.0, &mut borders.right)
        };
        let (y_sign, y_side) = if edges & TOP != 0 {
            (-1.0, &mut borders.top)
        } else {
            (1.0, &mut borders.bottom)
        };
        let x_room = min(
            x_sign * f64::from(*x_side),
            y_sign * f64::from(*y_side) * ratio,
        );
        *x_side = (x_sign * x_room) as i32;
        *y_side = (y_sign * x_room / ratio) as i32;
    }
    borders
}

#[no_mangle]
pub extern "C" fn tdesktop_editor_crop_resize(
    crop: Rect,
    inner: Rect,
    bounds: Rect,
    borders: Borders,
    edges: i32,
    mut dx: i32,
    mut dy: i32,
    keep_aspect: bool,
    ratio: f64,
    minimum: f64,
) -> Rect {
    let has_left = edges & LEFT != 0;
    let has_top = edges & TOP != 0;
    let x_factor = if has_left { 1 } else { -1 };
    let y_factor = if has_top { 1 } else { -1 };
    if keep_aspect {
        let sign = x_factor * y_factor;
        if ratio != 1.0 {
            dy = ((1.0 / ratio) * f64::from(dx) * f64::from(sign)) as i32;
        } else if dx * x_factor < dy * y_factor {
            dy = dx * sign;
        } else {
            dx = dy * sign;
        }
    }

    let min_width = if keep_aspect && ratio > 1.0 {
        minimum * ratio
    } else {
        minimum
    };
    let min_height = if keep_aspect && ratio < 1.0 {
        minimum / ratio
    } else {
        minimum
    };
    let x_inward = min(
        crop.width - min_width,
        if has_left {
            inner.right() - min_width - crop.x
        } else {
            crop.right() - min_width - inner.x
        },
    );
    let y_inward = min(
        crop.height - min_height,
        if has_top {
            inner.bottom() - min_height - crop.y
        } else {
            crop.bottom() - min_height - inner.y
        },
    );
    let x_min = x_factor * max(x_inward, 0.0) as i32;
    let y_min = y_factor * max(y_inward, 0.0) as i32;
    let (x_low, x_high) = if has_left {
        (borders.left, x_min)
    } else {
        (x_min, borders.right)
    };
    let (y_low, y_high) = if has_top {
        (borders.top, y_min)
    } else {
        (y_min, borders.bottom)
    };
    let dx = f64::from(clamp_drag(dx, x_low, x_high));
    let dy = f64::from(clamp_drag(dy, y_low, y_high));
    let left = if has_left { dx } else { 0.0 };
    let top = if has_top { dy } else { 0.0 };
    let right = if edges & RIGHT != 0 { -dx } else { 0.0 };
    let bottom = if edges & BOTTOM != 0 { -dy } else { 0.0 };

    let mut x = crop.x + left;
    let mut y = crop.y + top;
    let mut width = crop.width - left - right;
    let mut height = crop.height - top - bottom;
    let shift_x = max(x, bounds.x) - x;
    let shift_y = max(y, bounds.y) - y;
    x += shift_x;
    y += shift_y;
    width -= shift_x;
    height -= shift_y;
    Rect {
        x,
        y,
        width: min(x + width, bounds.right()) - x,
        height: min(y + height, bounds.bottom()) - y,
    }
}

#[no_mangle]
pub extern "C" fn tdesktop_editor_crop_move(
    mut crop: Rect,
    bounds: Rect,
    borders: Borders,
    dx: i32,
    dy: i32,
) -> Rect {
    crop.x += f64::from(clamp_drag(dx, borders.left, borders.right));
    crop.y += f64::from(clamp_drag(dy, borders.top, borders.bottom));
    crop.fit_inside(bounds)
}
