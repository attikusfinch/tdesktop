// This file is part of Telegram Desktop,
// the official desktop application for the Telegram messaging service.
//
// For license and copyright information please follow this link:
// https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL

#[repr(u8)]
enum Kind {
    Ellipse,
    RoundedRect,
    Arcs,
}

#[repr(C)]
pub struct Arc {
    segment: usize,
    from: f64,
    till: f64,
}

#[repr(C)]
pub struct Plan {
    kind: Kind,
    arc_count: usize,
}

/// For a segmented ellipse, `visible` points to `count` initialized bytes and
/// `arcs` points to writable storage for `count` entries without aliasing it.
#[no_mangle]
pub unsafe extern "C" fn tdesktop_outline_segments_plan(
    count: usize,
    rounded: bool,
    from_full_progress: f64,
    full: f64,
    quarter: f64,
    visible: *const u8,
    arcs: *mut Arc,
) -> Plan {
    if rounded || count <= 1 {
        return Plan {
            kind: if rounded {
                Kind::RoundedRect
            } else {
                Kind::Ellipse
            },
            arc_count: 0,
        };
    }

    let visible = unsafe { std::slice::from_raw_parts(visible, count) };
    let count_f = count as f64;
    let small = 160.0;
    let separator = if full > 1.1 * small * count_f {
        small
    } else {
        full / (count_f * 1.1)
    };
    let length = (full - separator * count_f) / count_f;
    let step = length + separator;
    let remaining = 1.0 - from_full_progress;
    let spin = separator * remaining;
    let mut start = 0.0 + (quarter + separator / 2.0) + 3.0 * spin;
    let mut arc_count = 0;
    let mut index = count;
    while index != 0 {
        index -= 1;
        if visible[index] == 0 {
            start += step;
            continue;
        }

        let segment = index;
        let from = start;
        let till = start + length;
        let mut added = spin;
        while index != 0 {
            start += step;
            if visible[index - 1] != 0 {
                break;
            }
            index -= 1;
            added += step * remaining;
        }

        unsafe {
            arcs.add(arc_count).write(Arc {
                segment,
                from,
                till: till + added,
            });
        }
        arc_count += 1;
    }

    Plan {
        kind: Kind::Arcs,
        arc_count,
    }
}
