// This file is part of Telegram Desktop.
// For license and copyright information see https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL.

const WIDE_SCALE: i32 = 3;
const TIMER_DELTA: i32 = 7;

type SafeRound = extern "C" fn(f64) -> i32;

#[repr(i32)]
pub enum Transition {
    Keep,
    Stop,
    Start,
}

#[repr(C)]
#[derive(Clone, Copy)]
pub struct Point {
    x: i32,
    y: i32,
}

impl Point {
    fn shifted(self, offset: i32) -> Self {
        Self {
            x: self.x + offset,
            y: self.y + offset,
        }
    }
}

#[repr(C)]
pub struct Square {
    origin: Point,
    size: i32,
}

#[repr(C)]
pub struct SquareF {
    x: f64,
    y: f64,
    size: f64,
}

#[repr(C)]
pub struct FramesSetup {
    count: i32,
    prepare_outer: bool,
}

#[repr(C)]
pub struct CacheLayout {
    wide_size: i32,
    skip: i32,
}

#[repr(C)]
pub struct CheckPaint {
    destination: Square,
    pixel_size: i32,
}

#[repr(C)]
pub struct CheckFrame {
    outer: Square,
    check_width: f64,
    cutout: SquareF,
}

#[repr(C)]
pub struct ImageFrame {
    photo: Square,
    opacity: f64,
    draw_outline: bool,
}

#[repr(C)]
pub struct BadgeFrame {
    destination: Point,
    logical_size: i32,
    pixel_size: i32,
    rebuild: bool,
}

#[repr(i32)]
pub enum OutlineKind {
    Default,
    Single,
    Segmented,
}

#[repr(C)]
pub struct Outline {
    bounds: SquareF,
    photo_size: i32,
    kind: OutlineKind,
}

#[no_mangle]
pub extern "C" fn tdesktop_round_checkbox_transition(
    changed: bool,
    normal: bool,
    instant: bool,
) -> Transition {
    if changed && normal {
        Transition::Start
    } else if changed || instant {
        Transition::Stop
    } else {
        Transition::Keep
    }
}

#[no_mangle]
pub extern "C" fn tdesktop_round_checkbox_frames_setup(
    duration: i32,
    display_inactive: bool,
) -> FramesSetup {
    FramesSetup {
        count: duration / TIMER_DELTA + 1,
        prepare_outer: !display_inactive,
    }
}

#[no_mangle]
pub extern "C" fn tdesktop_round_checkbox_frame_index(
    progress: f64,
    count: i32,
    round: SafeRound,
) -> i32 {
    round(progress * f64::from(count - 1))
}

#[no_mangle]
pub extern "C" fn tdesktop_round_checkbox_cache_layout(size: i32) -> CacheLayout {
    let wide_size = size * WIDE_SCALE;
    CacheLayout {
        wide_size,
        skip: (wide_size - size) / 2,
    }
}

#[no_mangle]
pub extern "C" fn tdesktop_round_checkbox_cache_ellipse(
    size: i32,
    border_width: i32,
    outer: bool,
    display_inactive: bool,
) -> SquareF {
    let half = f64::from(border_width) / 2.;
    let (offset, extent) = if outer {
        let layout = tdesktop_round_checkbox_cache_layout(size);
        (f64::from(layout.skip) - half, f64::from(size) + 2. * half)
    } else if display_inactive {
        (0., f64::from(size))
    } else {
        (half, f64::from(size) - 2. * half)
    };
    SquareF {
        x: offset,
        y: offset,
        size: extent,
    }
}

#[no_mangle]
pub extern "C" fn tdesktop_round_checkbox_paint(
    origin: Point,
    size: i32,
    dpr: i32,
    scale: f64,
    round: SafeRound,
) -> CheckPaint {
    CheckPaint {
        pixel_size: WIDE_SCALE * size * dpr,
        destination: wide_destination(origin, size, scale, round),
    }
}

fn wide_destination(origin: Point, size: i32, scale: f64, round: SafeRound) -> Square {
    let full = WIDE_SCALE * size;
    let mut scaled = round(f64::from(full) * scale);
    if scaled % 2 != full % 2 {
        scaled += 1;
    }
    let shift = (full - scaled) / 2;
    let margin = (WIDE_SCALE - 1) * size / 2;
    Square {
        origin: Point {
            x: origin.x - margin + shift,
            y: origin.y - margin + shift,
        },
        size: scaled,
    }
}

#[no_mangle]
pub extern "C" fn tdesktop_round_checkbox_frame(
    size: i32,
    border_width: i32,
    display_inactive: bool,
    index: i32,
    count: i32,
    bg_duration: f64,
    fg_duration: f64,
    round: SafeRound,
) -> CheckFrame {
    let progress = f64::from(index) / f64::from(count - 1);
    let round_progress = if progress >= bg_duration {
        1.
    } else {
        progress / bg_duration
    };
    let remaining = 1. - progress;
    let check_progress = if remaining >= fg_duration {
        0.
    } else {
        1. - remaining / fg_duration
    };
    let CacheLayout { wide_size, skip } = tdesktop_round_checkbox_cache_layout(size);
    let origin = Point { x: skip, y: skip };
    let outer = if display_inactive {
        Square { origin, size: 0 }
    } else {
        let max_scale = f64::from(size - border_width) / f64::from(size);
        let scale = round_progress + (1. - round_progress) * max_scale;
        wide_destination(origin, size, scale, round)
    };
    let remove = f64::from(size) * (1. - round_progress);
    let cutout_offset = (f64::from(wide_size) - remove) / 2.;
    CheckFrame {
        outer,
        check_width: check_progress * f64::from(size),
        cutout: SquareF {
            x: cutout_offset,
            y: cutout_offset,
            size: remove,
        },
    }
}

#[no_mangle]
pub extern "C" fn tdesktop_round_checkbox_badge_frame(
    origin: Point,
    radius: i32,
    added: i32,
    dpr: i32,
    cached_width: i32,
) -> BadgeFrame {
    let logical_size = (added + radius) * 2;
    let pixel_size = logical_size * dpr;
    BadgeFrame {
        destination: origin.shifted(-added),
        logical_size,
        pixel_size,
        rebuild: cached_width != pixel_size,
    }
}

#[no_mangle]
pub extern "C" fn tdesktop_round_checkbox_image_frame(
    origin: Point,
    radius: i32,
    target_radius: i32,
    animating: bool,
    selection: f64,
    round: SafeRound,
) -> ImageFrame {
    let photo = if animating {
        let scaled = round(
            f64::from(WIDE_SCALE)
                * (f64::from(radius) + f64::from(target_radius - radius) * selection),
        );
        let shift = WIDE_SCALE * radius - scaled;
        let margin = (WIDE_SCALE - 1) * radius;
        Square {
            origin: Point {
                x: origin.x - margin + shift,
                y: origin.y - margin + shift,
            },
            size: scaled * 2,
        }
    } else {
        Square {
            origin: origin.shifted(radius - target_radius),
            size: target_radius * 2,
        }
    };
    let draw_outline = selection > 0.;
    ImageFrame {
        photo,
        opacity: if draw_outline { selection.min(1.) } else { 0. },
        draw_outline,
    }
}

#[no_mangle]
pub extern "C" fn tdesktop_round_checkbox_outline(
    origin: Point,
    radius: i32,
    extend_twice: i32,
    outer_width: i32,
    rtl: bool,
    segments: i32,
) -> Outline {
    let photo_size = radius * 2;
    let left = if rtl {
        outer_width - origin.x - photo_size
    } else {
        origin.x
    };
    let add = f64::from(extend_twice) / 2.;
    Outline {
        bounds: SquareF {
            x: f64::from(left) - add,
            y: f64::from(origin.y) - add,
            size: f64::from(photo_size) + add + add,
        },
        photo_size,
        kind: match segments {
            0 => OutlineKind::Default,
            2.. => OutlineKind::Segmented,
            _ => OutlineKind::Single,
        },
    }
}

#[no_mangle]
pub extern "C" fn tdesktop_round_checkbox_icon_position(
    origin: Point,
    radius: i32,
    select_width: i32,
    check_size: i32,
) -> Point {
    origin.shifted(2 * radius + select_width - check_size)
}
