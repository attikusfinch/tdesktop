/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#[repr(C)]
#[derive(Clone, Copy)]
pub struct Range {
    min: f64,
    max: f64,
}

#[repr(C)]
pub struct Geometry {
    left: Range,
    right: Range,
    width: f64,
    inner_width: f64,
    side_width: f64,
    gap: f64,
}

#[repr(i32)]
pub enum DragArea {
    None,
    Middle,
    Left,
    Right,
}

#[repr(C)]
pub struct Press {
    area: DragArea,
    offset: f64,
}

#[repr(C)]
pub struct Recenter {
    start: f64,
    offset: f64,
    to_left: bool,
}

impl Range {
    fn contains(self, x: f64) -> bool {
        x >= self.min && x <= self.max
    }
}

fn bound(x: f64, min: f64, max: f64) -> f64 {
    if x < min {
        min
    } else if max < x {
        max
    } else {
        x
    }
}

impl Geometry {
    fn move_side(&mut self, left: bool, x: f64) {
        let w = self.side_width;
        if self.width < 2. * w + self.gap {
            return;
        }
        let (side, min) = if left {
            let right_limit = self.right.min - w - self.gap;
            let max = if right_limit <= 0. {
                self.inner_width
            } else {
                right_limit
            };
            (&mut self.left, bound(x, 0., max))
        } else {
            (
                &mut self.right,
                bound(x, self.left.max + self.gap, self.width),
            )
        };
        *side = Range { min, max: min + w };
    }

    fn pan(&mut self, to_left: bool, left: f64) {
        let span = self.right.min - self.left.min;
        let span = if span < self.gap { self.gap } else { span };
        if to_left {
            self.move_side(true, left);
            self.move_side(false, self.left.min + span);
        } else {
            self.move_side(false, left + span);
            self.move_side(true, self.right.min - span);
        }
    }

    fn limits(&self) -> Range {
        if self.inner_width == 0. {
            Range { min: 0., max: 0. }
        } else {
            Range {
                min: self.left.min / self.inner_width,
                max: (self.right.min - self.side_width) / self.inner_width,
            }
        }
    }

    fn set_limits(&mut self, limits: Range) {
        let left = limits.min * self.inner_width;
        let right = limits.max * self.inner_width + self.side_width;
        self.move_side(true, left);
        self.move_side(false, right);
    }
}

#[no_mangle]
pub extern "C" fn tdesktop_statistics_footer_press(
    geometry: &Geometry,
    x: f64,
    start: f64,
) -> Press {
    let area = if geometry.left.contains(x) {
        DragArea::Left
    } else if geometry.right.contains(x) {
        DragArea::Right
    } else if x < geometry.left.min || x > geometry.right.max {
        DragArea::None
    } else {
        DragArea::Middle
    };
    let side = match area {
        DragArea::Right => geometry.right,
        _ => geometry.left,
    };
    Press {
        area,
        offset: start - side.min,
    }
}

#[no_mangle]
pub extern "C" fn tdesktop_statistics_footer_drag(
    geometry: &mut Geometry,
    area: DragArea,
    x: f64,
    offset: f64,
) {
    let left = x - offset;
    match area {
        DragArea::None => (),
        DragArea::Middle => geometry.pan(left - geometry.left.min <= 0., left),
        DragArea::Left => geometry.move_side(true, left),
        DragArea::Right => geometry.move_side(false, left),
    }
}

#[no_mangle]
pub extern "C" fn tdesktop_statistics_footer_recenter(
    geometry: &Geometry,
    target: f64,
) -> Recenter {
    let start = geometry.left.min + (geometry.right.max - geometry.left.min) / 2.;
    Recenter {
        start,
        offset: start - geometry.left.min,
        to_left: target <= start,
    }
}

#[no_mangle]
pub extern "C" fn tdesktop_statistics_footer_pan(
    geometry: &mut Geometry,
    to_left: bool,
    x: f64,
    offset: f64,
) {
    geometry.pan(to_left, x - offset);
}

#[no_mangle]
pub extern "C" fn tdesktop_statistics_footer_limits(geometry: &Geometry) -> Range {
    geometry.limits()
}

#[no_mangle]
pub extern "C" fn tdesktop_statistics_footer_set_limits(geometry: &mut Geometry, limits: Range) {
    geometry.set_limits(limits);
}

#[no_mangle]
pub extern "C" fn tdesktop_statistics_footer_resize(geometry: &mut Geometry, width: f64) -> bool {
    let was = geometry.limits();
    geometry.width = width - geometry.side_width;
    geometry.inner_width = width - geometry.side_width * 2.;
    let restore = geometry.inner_width != 0. && was.max != 0.;
    if restore {
        geometry.set_limits(was);
    }
    restore
}
