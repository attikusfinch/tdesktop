/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
const LINES: i32 = 5;
const START: i32 = 0;
const CENTER: i32 = 1;
const END: i32 = 2;
const NONE: Sticky = Sticky {
    line: -1,
    anchor: START,
};
const CANDIDATES: usize = LINES as usize * 3;

#[repr(C)]
pub struct Geometry {
    bounds_start: f64,
    bounds_length: f64,
    canvas_start: f64,
    canvas_length: f64,
}

#[repr(C)]
#[derive(Clone, Copy, PartialEq, Eq)]
pub struct Sticky {
    line: i32,
    anchor: i32,
}

#[repr(i32)]
pub enum Transition {
    Unchanged = 0,
    Restart = 1,
    Continue = 2,
}

impl Sticky {
    fn priority(self) -> i32 {
        let line = match self.line {
            2 => 0,
            0 | 4 => 1,
            _ => 2,
        };
        let anchor = i32::from(self.anchor != CENTER);
        anchor * 3 + line
    }

    fn shift(self, geometry: &Geometry) -> f64 {
        let anchor = match self.anchor {
            START => geometry.bounds_start,
            CENTER => geometry.bounds_start + geometry.bounds_length / 2.0,
            _ => geometry.bounds_start + geometry.bounds_length,
        };
        let guide = geometry.canvas_start
            + geometry.canvas_length * f64::from(self.line) / f64::from(LINES - 1);
        guide - anchor
    }
}

#[no_mangle]
pub extern "C" fn tdesktop_editor_snapping_select(geometry: Geometry, trigger: f64) -> Sticky {
    let mut candidates: [Sticky; CANDIDATES] = std::array::from_fn(|index| Sticky {
        line: index as i32 / 3,
        anchor: [START, CENTER, END][index % 3],
    });
    candidates.sort_by_key(|sticky| sticky.priority());
    let mut kept = [0.0; CANDIDATES];
    let mut count = 0;
    let mut best = trigger;
    let mut result = NONE;
    for candidate in candidates {
        let shift = candidate.shift(&geometry);
        let distance = shift.abs();
        if distance > trigger
            || kept[..count]
                .iter()
                .any(|&other| (other - shift).abs() < trigger * 2.0)
        {
            continue;
        }
        kept[count] = shift;
        count += 1;
        if distance <= best {
            best = distance;
            result = candidate;
        }
    }
    result
}

#[no_mangle]
pub extern "C" fn tdesktop_editor_snapping_transition(
    current: Sticky,
    last: Sticky,
    next: Sticky,
) -> Transition {
    if current == next {
        Transition::Unchanged
    } else if next.line < 0 || next == last {
        Transition::Continue
    } else {
        Transition::Restart
    }
}

#[no_mangle]
pub extern "C" fn tdesktop_editor_snapping_offset(
    geometry: Geometry,
    sticky: Sticky,
    progress: f64,
) -> f64 {
    sticky.shift(&geometry) * progress
}
