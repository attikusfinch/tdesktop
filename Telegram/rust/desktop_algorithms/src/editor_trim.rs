/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/

const MIN_VISIBLE_SPAN: i64 = 2000;
const MIN_SELECTION: i64 = 100;
const COMPACT_ZOOM: i64 = 4;
const ZOOM_SNAP: f64 = 0.001;
const EDGE_SCROLL_FRAME: i64 = 16;
const EDGE_SCROLL_SPEED: f64 = 9.0; // Per second per pixel of overshoot.
const EDGE_SCROLL_MAX_SPEED: f64 = 3.0; // Strip widths per second.
const SCROLL_INDICATOR_FADE_ZOOM: f64 = 0.25;

#[repr(C)]
pub struct Limits {
    duration: i64,
    minimum: i64,
    maximum: i64,
}

impl Limits {
    fn min_selection(&self) -> i64 {
        self.minimum.max(MIN_SELECTION).clamp(0, self.maximum)
    }
}

#[repr(C)]
pub struct Range {
    from: i64,
    till: i64,
}

#[repr(C)]
pub struct View {
    zoom: f64,
    from: f64,
}

#[repr(C)]
pub struct Projection {
    duration: i64,
    view: View,
    width: i32,
}

impl Projection {
    fn span(&self) -> f64 {
        tdesktop_editor_trim_visible_span(self.duration, self.view.zoom)
    }
}

#[repr(i32)]
pub enum Drag {
    Left = 1,
    Right = 2,
    Head = 3,
    Window = 4,
}

fn max_zoom(duration: i64, trim_only: bool) -> f64 {
    let span = if trim_only {
        (duration / COMPACT_ZOOM).clamp(MIN_SELECTION, MIN_VISIBLE_SPAN)
    } else {
        MIN_VISIBLE_SPAN
    };
    (duration as f64 / span as f64).max(1.0)
}

#[no_mangle]
pub extern "C" fn tdesktop_editor_trim_initial(limits: Limits, range: Range) -> Range {
    let from = range
        .from
        .clamp(0, (limits.duration - limits.minimum).max(0));
    let limit = (from + limits.maximum).min(limits.duration);
    let till = if range.till > from {
        range.till.min(limit)
    } else {
        limit
    };
    Range { from, till }
}

#[no_mangle]
pub extern "C" fn tdesktop_editor_trim_set(limits: Limits, range: Range) -> Range {
    let minimum = limits.min_selection();
    let from = range.from.clamp(0, (limits.duration - minimum).max(0));
    let limit = (from + limits.maximum).min(limits.duration);
    let till = range.till.clamp((from + minimum).min(limit), limit);
    Range { from, till }
}

#[no_mangle]
pub extern "C" fn tdesktop_editor_trim_drag(
    limits: Limits,
    mut range: Range,
    drag: Drag,
    at: i64,
) -> Range {
    let minimum = limits.min_selection();
    match drag {
        Drag::Left => {
            range.from = at.clamp(0, (range.till - minimum).max(0));
            if range.till - range.from > limits.maximum {
                range.till = range.from + limits.maximum;
            }
        }
        Drag::Right => {
            range.till = at.clamp((range.from + minimum).min(limits.duration), limits.duration);
            if range.till - range.from > limits.maximum {
                range.from = range.till - limits.maximum;
            }
        }
        Drag::Head => {}
        Drag::Window => {
            let span = range.till - range.from;
            range.from = (at - span / 2).clamp(0, (limits.duration - span).max(0));
            range.till = range.from + span;
        }
    }
    range
}

#[no_mangle]
pub extern "C" fn tdesktop_editor_trim_drag_clamped(
    limits: Limits,
    range: Range,
    drag: Drag,
    cover: i64,
    forward: bool,
) -> bool {
    let minimum = limits.min_selection();
    match (drag, forward) {
        (Drag::Left, true) => range.from >= range.till - minimum,
        (Drag::Left | Drag::Window, false) => range.from <= 0,
        (Drag::Right | Drag::Window, true) => range.till >= limits.duration,
        (Drag::Right, false) => range.till <= range.from + minimum,
        (Drag::Head, true) => cover >= range.till,
        (Drag::Head, false) => cover <= range.from,
    }
}

#[no_mangle]
pub extern "C" fn tdesktop_editor_trim_view(
    duration: i64,
    trim_only: bool,
    requested: View,
) -> View {
    let zoom = requested.zoom.clamp(1.0, max_zoom(duration, trim_only));
    if zoom < 1.0 + ZOOM_SNAP {
        return View {
            zoom: 1.0,
            from: 0.0,
        };
    }
    let span = tdesktop_editor_trim_visible_span(duration, zoom);
    View {
        zoom,
        from: requested.from.clamp(0.0, duration as f64 - span),
    }
}

#[no_mangle]
pub extern "C" fn tdesktop_editor_trim_zoom(
    projection: Projection,
    trim_only: bool,
    factor: f64,
    offset: i32,
) -> View {
    let shift = offset.clamp(0, projection.width) as f64;
    let width = projection.width as f64;
    let anchor = projection.view.from + shift * projection.span() / width;
    let zoom = (projection.view.zoom * factor).clamp(1.0, max_zoom(projection.duration, trim_only));
    let span = tdesktop_editor_trim_visible_span(projection.duration, zoom);
    View {
        zoom,
        from: anchor - shift * span / width,
    }
}

#[no_mangle]
pub extern "C" fn tdesktop_editor_trim_scroll(projection: Projection, pixels: f64) -> f64 {
    projection.view.from + pixels * projection.span() / projection.width as f64
}

#[no_mangle]
pub extern "C" fn tdesktop_editor_trim_reveal(duration: i64, zoom: f64, range: Range) -> f64 {
    let span = tdesktop_editor_trim_visible_span(duration, zoom);
    let target = if (range.till - range.from) as f64 <= span {
        (range.from + range.till) as f64 / 2.0 - span / 2.0
    } else {
        range.from as f64
    };
    target.clamp(0.0, duration as f64 - span)
}

#[no_mangle]
pub extern "C" fn tdesktop_editor_trim_time_at(projection: Projection, offset: i32) -> i64 {
    if projection.width <= 0 {
        return 0;
    }
    let shift = offset.clamp(0, projection.width) as f64;
    let time = projection.view.from + shift * projection.span() / projection.width as f64;
    (time.round() as i64).clamp(0, projection.duration)
}

#[no_mangle]
pub extern "C" fn tdesktop_editor_trim_offset_at(projection: Projection, time: i64) -> i32 {
    let time = time.clamp(0, projection.duration) as f64;
    ((time - projection.view.from) * projection.width as f64 / projection.span()).round() as i32
}

#[no_mangle]
pub extern "C" fn tdesktop_editor_trim_visible_span(duration: i64, zoom: f64) -> f64 {
    duration as f64 / zoom
}

#[no_mangle]
pub extern "C" fn tdesktop_editor_trim_visible_from(from: f64) -> i64 {
    from.round() as i64
}

#[no_mangle]
pub extern "C" fn tdesktop_editor_trim_visible_till(duration: i64, view: View) -> i64 {
    let span = tdesktop_editor_trim_visible_span(duration, view.zoom);
    tdesktop_editor_trim_visible_from(view.from + span).min(duration)
}

#[no_mangle]
pub extern "C" fn tdesktop_editor_trim_edge_overshoot(offset: i32, width: i32) -> i32 {
    offset - offset.clamp(0, width)
}

#[no_mangle]
pub extern "C" fn tdesktop_editor_trim_edge_pixels(
    elapsed: i64,
    width: i32,
    overshoot: i32,
) -> f64 {
    let seconds = elapsed.min(EDGE_SCROLL_FRAME) as f64 / 1000.0;
    let limit = (width as f64 * EDGE_SCROLL_MAX_SPEED * seconds).max(1.0);
    (overshoot as f64 * EDGE_SCROLL_SPEED * seconds).clamp(-limit, limit)
}

#[no_mangle]
pub extern "C" fn tdesktop_editor_trim_selection_hidden(
    projection: Projection,
    endpoint: i64,
    left: bool,
) -> bool {
    if projection.view.zoom <= 1.0 {
        return false;
    }
    let width = projection.width;
    let offset = tdesktop_editor_trim_offset_at(projection, endpoint);
    if left {
        offset <= 0
    } else {
        offset >= width
    }
}

#[repr(C)]
pub struct Overview {
    shown: f64,
    left: f64,
    width: f64,
}

#[no_mangle]
pub extern "C" fn tdesktop_editor_trim_overview(
    projection: Projection,
    origin: i32,
    min_width: i32,
) -> Overview {
    let shown = ((projection.view.zoom - 1.0) / SCROLL_INDICATOR_FADE_ZOOM).clamp(0.0, 1.0);
    if shown <= 0.0 {
        return Overview {
            shown,
            left: 0.0,
            width: 0.0,
        };
    }
    let span = projection.span();
    let duration = projection.duration as f64;
    let strip_width = projection.width as f64;
    let width =
        (strip_width * span / duration).clamp(min_width.min(projection.width) as f64, strip_width);
    let ratio = projection.view.from / (duration - span).max(1.0);
    let left = origin as f64 + (strip_width - width) * ratio;
    Overview { shown, left, width }
}
