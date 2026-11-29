/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#[repr(C)]
#[derive(Clone, Copy, Default)]
pub struct Rect {
    x: i32,
    y: i32,
    width: i32,
    height: i32,
}

#[repr(C)]
#[derive(Clone, Copy, Default)]
pub struct Point {
    x: i32,
    y: i32,
}

#[repr(C)]
#[derive(Clone, Copy, Default)]
pub struct Span {
    source: i32,
    source_size: i32,
    target: i32,
    target_size: i32,
}

#[repr(C)]
#[derive(Clone, Copy, Default)]
pub struct MorphLayout {
    source: Rect,
    from: Rect,
    cut: Point,
    edge_row: i32,
}

#[repr(C)]
#[derive(Clone, Copy, Default)]
pub struct Padding {
    left: i32,
    right: i32,
    top: i32,
}

#[repr(C)]
#[derive(Clone, Copy, Default)]
pub struct PaintSpans {
    column: Span,
    rows: [Span; 3],
}

#[repr(C)]
#[derive(Clone, Copy, Default)]
pub struct ResizePlan {
    parts: [PaintSpans; 9],
}

impl Rect {
    fn right(self) -> i32 {
        self.x + self.width
    }
    fn bottom(self) -> i32 {
        self.y + self.height
    }
    fn empty(self) -> bool {
        self.width <= 0 || self.height <= 0
    }
    // Refresh only joins the captured source, last measured text and measured bubble.
    // Each has positive width and height.
    fn union(self, other: Self) -> Self {
        let x = self.x.min(other.x);
        let y = self.y.min(other.y);
        Self {
            x,
            y,
            width: self.right().max(other.right()) - x,
            height: self.bottom().max(other.bottom()) - y,
        }
    }
}

fn cut(from: i32, till: i32, fallback: i32) -> (i32, i32) {
    if from >= till {
        (fallback, 0)
    } else {
        (from + (till - from) / 2, till - from)
    }
}

impl Span {
    fn equal(source: i32, target: i32, size: i32) -> Self {
        Self {
            source,
            source_size: size,
            target,
            target_size: size,
        }
    }
}

fn resize_spans(size: i32, target: i32, cut: i32) -> [Span; 3] {
    let empty = Span::default();
    if target == size {
        [Span::equal(0, 0, size), empty, empty]
    } else if target > size {
        let at = cut.clamp(0, size);
        let growth = target - size;
        [
            Span::equal(0, 0, at),
            Span {
                source: at.min(size - 1),
                source_size: 1,
                target: at,
                target_size: growth,
            },
            Span::equal(at, at + growth, size - at),
        ]
    } else {
        let crop = size - target;
        let start = (cut - crop / 2).max(0).min(target);
        let kept = size - start - crop;
        [
            Span::equal(0, 0, start),
            Span::equal(start + crop, start, kept),
            empty,
        ]
    }
}

fn split_span(span: Span, from: i32, till: i32) -> [Span; 3] {
    let empty = Span::default();
    if span.source_size != span.target_size {
        if span.source >= from && span.source < till {
            return [empty, span, empty];
        }
        return [span, empty, empty];
    }
    let shift = span.target - span.source;
    let part = |start, end| Span::equal(start, start + shift, end - start);
    let end = span.source + span.source_size;
    let first = from.clamp(span.source, end);
    let last = till.clamp(first, end);
    [part(span.source, first), part(first, last), part(last, end)]
}

fn cap_phase(progress: f64, duration: f64, phase_duration: f64) -> f64 {
    let phase = progress * duration / phase_duration;
    if 1. < phase {
        1.
    } else {
        phase
    }
}

type RoundPixel = extern "C" fn(f64) -> i32;

fn interpolate(from: i32, to: i32, progress: f64, round_pixel: RoundPixel) -> i32 {
    round_pixel(f64::from(from) + f64::from(to - from) * progress)
}

#[no_mangle]
pub extern "C" fn tdesktop_message_sending_text_flight_ink(ink: Rect, ratio: i32) -> Rect {
    let x = ink.x / ratio;
    let y = ink.y / ratio;
    let right = (ink.right() + ratio - 1) / ratio;
    let bottom = (ink.bottom() + ratio - 1) / ratio;
    Rect {
        x,
        y,
        width: right - x,
        height: bottom - y,
    }
}

#[no_mangle]
pub extern "C" fn tdesktop_message_sending_text_flight_scroll_eligible(
    hidden: i32,
    top: i32,
    line: i32,
    descent: i32,
) -> bool {
    hidden <= 3 * line && top <= hidden && top + descent >= hidden
}

#[no_mangle]
pub extern "C" fn tdesktop_message_sending_text_flight_too_tall(
    height: i32,
    field_max: i32,
) -> bool {
    f64::from(height) > f64::from(field_max) * 1.5
}

#[no_mangle]
pub extern "C" fn tdesktop_message_sending_text_flight_simple(
    single_line: bool,
    text_height: i32,
    source_height: i32,
    line: i32,
) -> bool {
    single_line && text_height < source_height + line / 2
}

#[no_mangle]
pub extern "C" fn tdesktop_message_sending_text_flight_morph_layout(
    source: Rect,
    text: Rect,
    bubble: Rect,
    body: Rect,
    info: Rect,
    info_width: i32,
    radius: i32,
    padding: Padding,
    info_left: bool,
    rtl: bool,
) -> MorphLayout {
    let limit = if info.empty() {
        if info_left {
            body.x + radius
        } else {
            body.right() - radius
        }
    } else if info_left {
        info.right()
    } else {
        info.x
    };
    let from = text.x + (if info_left { info_width } else { 0 }).max(radius - padding.left);
    let till = text.right() - (if info_left { 0 } else { info_width }).max(radius - padding.right);
    let (column, column_allowance) = if info_left {
        cut(from.max(limit), till, limit)
    } else {
        cut(from, till.min(limit), limit - 1)
    };
    let rows_limit = body.bottom() - radius;
    let rows_limit = if info.empty() {
        rows_limit
    } else {
        rows_limit.min(info.y)
    };
    let (row, row_allowance) = cut(
        text.y + 0.max(radius - padding.top),
        rows_limit,
        rows_limit - 1,
    );
    let edge_row = if row_allowance != 0 {
        row
    } else {
        (body.y + radius)
            .max(text.y)
            .min(body.bottom() - radius - 1)
    };
    let width = bubble.width + (source.width - text.width).max(column_allowance);
    let height = bubble.height + (source.height - text.height).max(-row_allowance);
    MorphLayout {
        source: Rect {
            x: if rtl {
                text.right() - source.width
            } else {
                text.x
            },
            y: text.bottom() - source.height,
            ..source
        },
        from: Rect {
            x: if rtl {
                bubble.right() - width
            } else {
                bubble.x
            },
            y: bubble.bottom() - height,
            width,
            height,
        },
        cut: Point { x: column, y: row },
        edge_row,
    }
}

#[no_mangle]
pub extern "C" fn tdesktop_message_sending_text_flight_resize(
    source: Rect,
    target: Rect,
    cut: Point,
    info: Rect,
    edge_row: i32,
) -> ResizePlan {
    let rows = resize_spans(source.height, target.height, cut.y - source.y);
    let columns = resize_spans(source.width, target.width, cut.x - source.x);
    let mut plan = ResizePlan {
        parts: [PaintSpans::default(); 9],
    };
    if target.height <= source.height || edge_row == cut.y {
        for (part, column) in plan.parts.iter_mut().zip(columns) {
            *part = PaintSpans { column, rows };
        }
    } else {
        let edge_rows = resize_spans(source.height, target.height, edge_row - source.y);
        let info_from = info.x - source.x;
        let info_till = info.right() - source.x;
        for (slot, column) in plan.parts.chunks_exact_mut(3).zip(columns) {
            let parts = split_span(column, info_from, info_till);
            slot[0] = PaintSpans {
                column: parts[0],
                rows: edge_rows,
            };
            slot[1] = PaintSpans {
                column: parts[1],
                rows,
            };
            slot[2] = PaintSpans {
                column: parts[2],
                rows: edge_rows,
            };
        }
    }
    plan
}

#[no_mangle]
pub extern "C" fn tdesktop_message_sending_text_flight_mix(
    progress: f64,
    duration: f64,
    fade_duration: f64,
) -> f64 {
    cap_phase(progress, duration, fade_duration)
}

#[no_mangle]
pub extern "C" fn tdesktop_message_sending_text_flight_reveal(
    height: i32,
    lift: i32,
    lead: i32,
    rise: f64,
    progress: f64,
    duration: f64,
    fade_duration: f64,
    round_pixel: RoundPixel,
) -> i32 {
    if lift <= 0 {
        return interpolate(height, 0, rise, round_pixel);
    }
    // The box closes its lead on the fade. Match it to keep the message above clear.
    let start = height - lift;
    let follow = lead.clamp(0, start.max(0));
    let fade = cap_phase(progress, duration, fade_duration);
    interpolate(start - follow, 0, rise, round_pixel) + interpolate(follow, 0, fade, round_pixel)
}

#[no_mangle]
pub extern "C" fn tdesktop_message_sending_text_flight_box(
    from: Rect,
    to: Rect,
    progress: f64,
    round_pixel: RoundPixel,
) -> Rect {
    let x = interpolate(from.x, to.x, progress, round_pixel);
    let y = interpolate(from.y, to.y, progress, round_pixel);
    Rect {
        x,
        y,
        width: interpolate(from.right(), to.right(), progress, round_pixel) - x,
        height: interpolate(from.bottom(), to.bottom(), progress, round_pixel) - y,
    }
}

#[no_mangle]
pub extern "C" fn tdesktop_message_sending_text_flight_target_y(
    y: i32,
    top: i32,
    bottom: i32,
    height: i32,
    padding: i32,
) -> i32 {
    y.clamp(top, top.max(bottom - height - padding))
}

#[no_mangle]
pub extern "C" fn tdesktop_message_sending_text_flight_offset(
    residual: Point,
    progress: f64,
    duration: f64,
    slide_duration: f64,
    rise: f64,
    round_pixel: RoundPixel,
) -> Point {
    let t = cap_phase(progress, duration, slide_duration) - 1.;
    let t2 = t * t;
    let x = 1. - (t2 * t2 * t + 1.);
    let y = 1. - rise;
    Point {
        x: round_pixel(f64::from(residual.x) * x),
        y: round_pixel(f64::from(residual.y) * y),
    }
}

#[no_mangle]
pub extern "C" fn tdesktop_message_sending_text_flight_refresh_bounds(
    bubble: Rect,
    source: Rect,
    text: Rect,
    previous: Rect,
) -> Rect {
    if bubble.empty() {
        previous
    } else {
        bubble.union(source).union(text)
    }
}
