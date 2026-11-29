#[repr(C)]
pub struct WaveformView {
    duration: i64,
    from: i64,
    span: f64,
    bar_width: f64,
    min_height: f64,
    ratio: f64,
    x: i32,
    bottom: i32,
    width: i32,
    height: i32,
    slots: i32,
    peak: i32,
}

#[repr(C)]
pub struct Bar {
    x: f64,
    y: f64,
    height: f64,
}

#[repr(C)]
pub struct Label {
    x: i32,
    width: i32,
    fade: bool,
}

#[repr(i32)]
pub enum TrackAction {
    Stop,
    Reuse,
    Replace,
}

#[repr(i32)]
pub enum PlayAction {
    Keep,
    Start,
    Stop,
}

#[no_mangle]
pub extern "C" fn tdesktop_editor_audio_timeline_bar_count(duration: i64) -> i32 {
    (duration / 20).clamp(1, 16_384) as i32
}

// The caller keeps the waveform storage alive for the duration of this call.
#[no_mangle]
pub unsafe extern "C" fn tdesktop_editor_audio_timeline_peak(
    bars: *const u16,
    count: usize,
) -> u16 {
    if count == 0 {
        return 0;
    }
    std::slice::from_raw_parts(bars, count)
        .iter()
        .copied()
        .max()
        .unwrap_or_default()
}

#[no_mangle]
pub extern "C" fn tdesktop_editor_audio_timeline_slots(width: i32, skip: i32) -> i32 {
    (width / skip).max(1)
}

// The painter supplies a nonempty waveform and a writable buffer for consecutive slots.
#[no_mangle]
pub unsafe extern "C" fn tdesktop_editor_audio_timeline_bars(
    bars: *const u16,
    count: usize,
    view: WaveformView,
    first_slot: i32,
    output: *mut Bar,
    output_count: usize,
) {
    let bars = std::slice::from_raw_parts(bars, count);
    let slots = f64::from(view.slots);
    let spacing = f64::from(view.width) / slots;
    let bar_duration = view.duration as f64 / count as f64;
    let bar_at = |slot| (view.from as f64 + f64::from(slot) * view.span / slots) / bar_duration;
    let end = count as i32 - 1;
    for offset in 0..output_count {
        let index = first_slot + offset as i32;
        let first = (bar_at(index).floor() as i32).clamp(0, end);
        let last = (bar_at(index + 1).ceil() as i32)
            .saturating_sub(1)
            .clamp(first, end);
        let peak = bars[first as usize..=last as usize]
            .iter()
            .copied()
            .max()
            .unwrap_or_default();
        let height = (f64::from(peak) / f64::from(view.peak) * f64::from(view.height) * view.ratio)
            .max(view.min_height);
        output.add(offset).write(Bar {
            x: f64::from(view.x) + f64::from(index) * spacing + (spacing - view.bar_width) / 2.0,
            y: f64::from(view.bottom) - height,
            height,
        });
    }
}

#[no_mangle]
pub extern "C" fn tdesktop_editor_audio_timeline_available(
    left: i32,
    right: i32,
    strip_left: i32,
    strip_right: i32,
    skip: i32,
) -> i32 {
    right.min(strip_right) - left.max(strip_left) - 2 * skip
}

#[no_mangle]
pub extern "C" fn tdesktop_editor_audio_timeline_label(
    left: i32,
    right: i32,
    strip_left: i32,
    strip_right: i32,
    available: i32,
    icon: i32,
    icon_skip: i32,
    author: i32,
    dot_skip: i32,
    title: i32,
) -> Label {
    let full = icon + icon_skip + author + dot_skip + title;
    let width = full.min(available);
    Label {
        x: (left.max(strip_left) + right.min(strip_right)) / 2 - width / 2,
        width,
        fade: full > available,
    }
}

#[no_mangle]
pub extern "C" fn tdesktop_editor_audio_timeline_baseline(
    center: i32,
    height: i32,
    ascent: i32,
) -> f64 {
    f64::from(center) - f64::from(height) / 2.0 + f64::from(ascent)
}

#[no_mangle]
pub extern "C" fn tdesktop_editor_audio_timeline_track_action(
    has_track: bool,
    same_track: bool,
) -> TrackAction {
    if !has_track {
        TrackAction::Stop
    } else if same_track {
        TrackAction::Reuse
    } else {
        TrackAction::Replace
    }
}

#[no_mangle]
pub extern "C" fn tdesktop_editor_audio_timeline_play_action(
    playing: bool,
    has_player: bool,
) -> PlayAction {
    if playing == has_player {
        PlayAction::Keep
    } else if playing {
        PlayAction::Start
    } else {
        PlayAction::Stop
    }
}

#[no_mangle]
pub extern "C" fn tdesktop_editor_audio_timeline_child_width(width: i32) -> i32 {
    width.max(1)
}

#[no_mangle]
pub extern "C" fn tdesktop_editor_audio_timeline_child_y(height: i32, child_height: i32) -> i32 {
    (height - child_height) / 2
}
