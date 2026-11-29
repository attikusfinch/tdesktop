// This file is part of Telegram Desktop.
// For license and copyright information see https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL.

const ROUND_PERIOD: i32 = 800;
const SPEAKING_PERIOD: i32 = 3200;
const SPEAKING_FADE: i64 = 400;

type Ease = extern "C" fn(f64) -> f64;

#[repr(C)]
pub struct Timing {
    now: i64,
    started: i64,
    period: i32,
    disabled: bool,
}

impl Timing {
    fn frame(&self) -> i32 {
        if self.disabled {
            0
        } else {
            ((self.now - self.started).max(0) % i64::from(self.period)) as i32
        }
    }

    fn progress(&self) -> f64 {
        f64::from(self.frame()) / f64::from(self.period)
    }
}

#[repr(C)]
pub struct Point {
    x: f64,
    y: f64,
}

#[repr(C)]
pub struct Rect {
    x: f64,
    y: f64,
    width: f64,
    height: f64,
}

#[repr(C)]
pub struct Dot {
    center: Point,
    radius: f64,
}

#[repr(C)]
pub struct TypingFrame {
    dots: [Dot; 3],
}

#[no_mangle]
pub extern "C" fn tdesktop_send_action_animations_typing(
    timing: Timing,
    x: i32,
    y: i32,
    offset: Point,
    step: i32,
    delay: i32,
    half: i32,
    small: i32,
    large: i32,
    denominator: f64,
    ease_out_circ: Ease,
) -> TypingFrame {
    let mut frame = timing.frame();
    let mut x = f64::from(x) + 0.5 + offset.x;
    let y = f64::from(y) - 0.5 + offset.y;
    let dots = std::array::from_fn(|_| {
        let mut radius = f64::from(small) / denominator;
        if frame < 2 * half {
            let delta = f64::from(large - small) / denominator;
            let scale = if frame < half {
                ease_out_circ(f64::from(frame) / f64::from(half))
            } else {
                1.0 - ease_out_circ(f64::from(frame - half) / f64::from(half))
            };
            radius += delta * scale;
        }
        let dot = Dot {
            center: Point { x, y },
            radius,
        };
        x += f64::from(step);
        frame = (frame + timing.period - delay) % timing.period;
        dot
    });
    TypingFrame { dots }
}

#[repr(C)]
pub struct Arc {
    rect: Rect,
    opacity: f64,
}

#[repr(C)]
pub struct RecordFrame {
    arcs: [Arc; 4],
}

fn edge_opacity(index: usize, count: usize, progress: f64) -> f64 {
    if index == 0 {
        progress
    } else if index == count - 1 {
        1.0 - progress
    } else {
        1.0
    }
}

#[no_mangle]
pub extern "C" fn tdesktop_send_action_animations_record(
    timing: Timing,
    x: i32,
    y: i32,
    offset_x: i32,
    offset_y: i32,
    step: i32,
) -> RecordFrame {
    let progress = timing.progress();
    let mut size = f64::from(offset_x) + f64::from(step) * progress;
    let y = f64::from(y + offset_y);
    let arcs = std::array::from_fn(|index| {
        let rect = Rect {
            x: f64::from(x) - size,
            y: y - size,
            width: 2.0 * size,
            height: 2.0 * size,
        };
        size += f64::from(step);
        Arc {
            rect,
            opacity: edge_opacity(index, 4, progress),
        }
    });
    RecordFrame { arcs }
}

#[repr(C)]
pub struct RoundFrame {
    dot: Dot,
    opacity: f64,
}

#[no_mangle]
pub extern "C" fn tdesktop_send_action_animations_round_period() -> i32 {
    ROUND_PERIOD
}

#[no_mangle]
pub extern "C" fn tdesktop_send_action_animations_round(
    timing: Timing,
    disabled: bool,
    x: i32,
    y: i32,
    offset_x: i32,
    offset_y: i32,
    radius: i32,
) -> RoundFrame {
    let frame = timing.frame();
    let half = timing.period / 2;
    let progress = if disabled {
        1.0
    } else if frame < half {
        f64::from(frame) / f64::from(half)
    } else {
        1.0 - f64::from(frame - half) / f64::from(half)
    };
    let minimum = 55.0 / 255.0;
    let radius = f64::from(radius);
    RoundFrame {
        dot: Dot {
            center: Point {
                x: f64::from(x + offset_x) + radius,
                y: f64::from(y + offset_y),
            },
            radius,
        },
        opacity: minimum + (1.0 - minimum) * progress,
    }
}

#[repr(C)]
pub struct UploadFrame {
    position: Point,
    restore: Point,
    size: f64,
    opacity: [f64; 3],
}

#[no_mangle]
pub extern "C" fn tdesktop_send_action_animations_upload(
    timing: Timing,
    x: i32,
    y: i32,
    offset: Point,
    step: i32,
    size_numerator: i32,
    denominator: f64,
) -> UploadFrame {
    let progress = timing.progress();
    let step = f64::from(step);
    let x = offset.x + (f64::from(x) + step * progress);
    let y = offset.y + f64::from(y);
    UploadFrame {
        position: Point { x, y },
        // Match the successive QPointF additions before undoing the translation.
        restore: Point {
            x: -(((x + step) + step) + step),
            y: -y,
        },
        size: f64::from(size_numerator) / denominator,
        opacity: std::array::from_fn(|index| edge_opacity(index, 3, progress)),
    }
}

#[repr(C)]
pub struct SpeakingFade {
    start_started: i64,
    finish_started: i64,
}

#[no_mangle]
pub extern "C" fn tdesktop_send_action_animations_speaking_period() -> i32 {
    SPEAKING_PERIOD
}

#[no_mangle]
pub extern "C" fn tdesktop_send_action_animations_speaking_restart(
    mut fade: SpeakingFade,
    now: i64,
) -> SpeakingFade {
    if fade.finish_started != 0 {
        let left_to_finish = fade.finish_started + SPEAKING_FADE - now;
        fade.start_started = now - left_to_finish.max(0);
        fade.finish_started = 0;
    }
    fade
}

#[repr(C)]
pub struct SpeakingFinish {
    finish_started: i64,
    finished: bool,
}

#[no_mangle]
pub extern "C" fn tdesktop_send_action_animations_speaking_finish(
    fade: SpeakingFade,
    now: i64,
) -> SpeakingFinish {
    let (finish_started, finished) = if fade.finish_started != 0 {
        (
            fade.finish_started,
            fade.finish_started + SPEAKING_FADE <= now,
        )
    } else if fade.start_started >= now {
        (0, true)
    } else {
        (
            now - (fade.start_started + SPEAKING_FADE - now).max(0),
            false,
        )
    };
    SpeakingFinish {
        finish_started,
        finished,
    }
}

#[repr(C)]
pub struct SpeakingFrame {
    bars: [Rect; 3],
    radius: f64,
}

#[no_mangle]
pub extern "C" fn tdesktop_send_action_animations_speaking(
    timing: Timing,
    fade: SpeakingFade,
    idle: bool,
    x: i32,
    y: i32,
    badge_size: i32,
    numerator: i32,
    denominator: f64,
) -> SpeakingFrame {
    let (frame, started) = if idle {
        (0, 0.0)
    } else {
        let started = if fade.finish_started != 0 {
            1.0 - (timing.now - fade.finish_started) as f64 / SPEAKING_FADE as f64
        } else {
            (timing.now - fade.start_started) as f64 / SPEAKING_FADE as f64
        };
        (timing.frame(), started.clamp(0.0, 1.0))
    };
    let line = f64::from(numerator) / (2.0 * denominator);
    let stage_duration = SPEAKING_PERIOD / 8;
    let stage = frame / stage_duration;
    let progress = f64::from(frame - stage * stage_duration) / f64::from(stage_duration);
    let (side, middle) = if started == 0.0 {
        (2.0 * line, 2.0 * line)
    } else {
        let blend = |result| {
            if started == 1.0 {
                result
            } else {
                started * result + ((1.0 - started) * 2.0 * line)
            }
        };
        let middle = line
            + match stage {
                0 | 4 | 6 => 4.0 * line * progress,
                1 | 5 | 7 => 4.0 * line * (1.0 - progress),
                2 => 2.0 * line * progress,
                3 => 2.0 * line * (1.0 - progress),
                _ => 0.0,
            };
        let side = line
            + match stage {
                0 | 4 => 2.0 * line * (1.0 - progress),
                1 | 5 => 4.0 * line * progress,
                2 | 6 => 4.0 * line * (1.0 - progress),
                3 | 7 => 2.0 * line * progress,
                _ => 0.0,
            };
        (blend(side), blend(middle))
    };
    let half = f64::from(badge_size) / 2.0;
    let center_y = f64::from(y) + half;
    let mut left = f64::from(x) + half - 4.0 * line;
    let bars = [side, middle, side].map(|size| {
        // The original draw lambda narrowed both arguments to float.
        let size = size as f32;
        let rect = Rect {
            x: f64::from(left as f32),
            y: center_y - f64::from(size),
            width: 2.0 * line,
            height: f64::from(2.0 * size),
        };
        left += 3.0 * line;
        rect
    });
    SpeakingFrame { bars, radius: line }
}

#[repr(C)]
pub struct Eye {
    out_width: f64,
    out_height: f64,
    step: f64,
    in_left_offset: f64,
    in_right_offset: f64,
    out_x_offset: f64,
    in_size: f64,
}

#[repr(C)]
pub struct EyeRects {
    outline: Rect,
    pupil: Rect,
}

#[repr(C)]
pub struct StickerFrame {
    eyes: [EyeRects; 2],
}

#[no_mangle]
pub extern "C" fn tdesktop_send_action_animations_sticker(
    timing: Timing,
    x: i32,
    y: i32,
    eye: Eye,
    ease_in_circ: Ease,
    ease_out_circ: Ease,
    ease_out_quint: Ease,
) -> StickerFrame {
    let frame = f64::from(timing.frame());
    let half = f64::from(timing.period / 2);
    let increment = frame < half;
    let progress = frame / (half / 2.0) - if increment { 0.0 } else { 2.0 };
    let animation_progress = progress.min(1.0);

    let min_progress = 0.3;
    let inward = ease_in_circ((animation_progress / min_progress).min(1.0));
    let inward_reverse = 1.0 - inward;
    let outward = ease_out_circ(if animation_progress < min_progress {
        0.0
    } else {
        (animation_progress - min_progress) / (1.0 - min_progress)
    });
    let in_x = eye.in_left_offset * if increment { inward } else { inward_reverse }
        + eye.in_right_offset * if increment { inward_reverse } else { inward };
    let in_y = (eye.out_height - eye.in_size) / 2.0;
    let out_left = eye.out_x_offset
        * if increment {
            1.0 - ease_out_circ(progress / 2.0)
        } else {
            ease_out_quint(progress / 2.0)
        };
    let out_scale_offset = (inward - outward) * 1.5;
    let left = f64::from(x) + out_left;
    let top = f64::from(y);
    let eyes = std::array::from_fn(|index| {
        let current_left = left + (eye.out_width + eye.step) * index as f64;
        EyeRects {
            outline: Rect {
                x: current_left,
                y: top + out_scale_offset,
                width: eye.out_width,
                height: eye.out_height - out_scale_offset,
            },
            pupil: Rect {
                x: current_left + in_x,
                y: top + in_y,
                width: eye.in_size,
                height: eye.in_size,
            },
        }
    });
    StickerFrame { eyes }
}
