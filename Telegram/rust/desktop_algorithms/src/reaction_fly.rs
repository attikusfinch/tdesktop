// This file is part of Telegram Desktop.
// For license and copyright information see https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL.

use std::ffi::c_int;

const FLY_DURATION: i64 = 300;
const MINI_COUNT: usize = 7;
const MINI_DURATION_MIN: c_int = 700;
const MINI_DURATION_MAX: c_int = 1400;
const MINI_SCALE_IN: f64 = 200. / MINI_DURATION_MAX as f64;
const MINI_SCALE_OUT: f64 = 200. / MINI_DURATION_MAX as f64;
const MINI_SCALE_MIN: f64 = 0.6;
const MINI_SCALE_MAX: f64 = 0.9;
const MINI_SCALE_STEPS: c_int = 16384;

#[repr(C)]
pub struct Parabola {
    a: f64,
    b: f64,
}

#[no_mangle]
pub extern "C" fn tdesktop_reaction_fly_parabola(from: c_int, to: c_int, top: c_int) -> Parabola {
    // For y(t) = a*t² + b*t relative to from, y(1) = a + b.
    // At the apex t₀, b = -2*a*t₀, so a = y(1) / (1 - 2*t₀).
    // Equal endpoints put the apex at t = 0.5.
    let shift = to - from;
    let apex = shift.min(0) - top;
    let a = if shift == 0 {
        f64::from(-4 * apex)
    } else {
        let ratio = f64::from(apex) / f64::from(shift);
        let root = (ratio * (ratio - 1.)).sqrt();
        let time = if shift > 0 {
            ratio + root
        } else {
            ratio - root
        };
        f64::from(shift) / (1. - 2. * time)
    };
    Parabola {
        a,
        b: f64::from(shift) - a,
    }
}

#[no_mangle]
pub extern "C" fn tdesktop_reaction_fly_parabola_value(
    parabola: Parabola,
    from: c_int,
    progress: f64,
) -> f64 {
    parabola.a * progress * progress + parabola.b * progress + f64::from(from)
}

#[no_mangle]
pub extern "C" fn tdesktop_reaction_fly_duration() -> i64 {
    FLY_DURATION
}

#[no_mangle]
pub extern "C" fn tdesktop_reaction_fly_mini_duration() -> i64 {
    i64::from(MINI_DURATION_MAX)
}

#[repr(C)]
pub struct FlightPhase {
    source_opacity: f64,
    paint_source: bool,
    paint_center: bool,
}

#[no_mangle]
pub extern "C" fn tdesktop_reaction_fly_phase(progress: f64) -> FlightPhase {
    let paint_source = progress < 1.;
    FlightPhase {
        source_opacity: if paint_source { 1. - progress } else { 0. },
        paint_source,
        paint_center: progress > 0.,
    }
}

#[no_mangle]
pub extern "C" fn tdesktop_reaction_fly_effect_scale_progress(
    left: c_int,
    rate: f64,
    scale_out_duration: i64,
) -> f64 {
    let duration = f64::from(left) * 1000. / rate;
    if duration < scale_out_duration as f64 {
        duration / scale_out_duration as f64
    } else {
        1.
    }
}

#[no_mangle]
pub extern "C" fn tdesktop_reaction_fly_scale(progress: f64, target: f64) -> f64 {
    1. * progress + target * (1. - progress)
}

#[repr(C)]
pub struct MiniCopy {
    max_scale: f64,
    duration: f64,
    fly_up: c_int,
    final_x: c_int,
    final_y: c_int,
}

#[no_mangle]
pub extern "C" fn tdesktop_reaction_fly_mini_count() -> usize {
    MINI_COUNT
}

#[no_mangle]
pub extern "C" fn tdesktop_reaction_fly_generate_mini(
    size: c_int,
    custom_size: c_int,
    multiplier: f64,
    random_index: extern "C" fn(c_int) -> c_int,
) -> MiniCopy {
    let between = |a: c_int, b: c_int| {
        let low = a.min(b);
        low + random_index(a.max(b) - low + 1)
    };
    let random = f64::from(random_index(MINI_SCALE_STEPS)) / f64::from(MINI_SCALE_STEPS - 1);
    let scale = MINI_SCALE_MIN + (MINI_SCALE_MAX - MINI_SCALE_MIN) * random;
    let max_scale = scale * multiplier;
    let duration = between(MINI_DURATION_MIN, MINI_DURATION_MAX);
    let max_size = (max_scale * f64::from(custom_size)).ceil() as c_int;
    let max_half = (max_size + 1) / 2;
    let fly_up_till = (size - max_half).max(size / 4 + 1);
    let duration = f64::from(duration) / f64::from(MINI_DURATION_MAX);
    let fly_up = between(size / 4, fly_up_till);
    let final_x = between(-size, size);
    let final_y = between(size - size / 4, size);
    MiniCopy {
        max_scale,
        duration,
        fly_up,
        final_x,
        final_y,
    }
}

#[repr(C)]
pub struct MiniPhase {
    progress: f64,
    scale: f64,
    visible: bool,
}

#[no_mangle]
pub extern "C" fn tdesktop_reaction_fly_mini_phase(
    progress: f64,
    duration: f64,
    max_scale: f64,
) -> MiniPhase {
    if progress >= duration {
        return MiniPhase {
            progress: 0.,
            scale: 0.,
            visible: false,
        };
    }
    let value = progress / duration;
    let scale = if progress < MINI_SCALE_IN {
        max_scale * progress / MINI_SCALE_IN
    } else if progress <= duration - MINI_SCALE_OUT {
        max_scale
    } else {
        max_scale * (duration - progress) / MINI_SCALE_OUT
    };
    MiniPhase {
        progress: value,
        scale,
        visible: true,
    }
}
