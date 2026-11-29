// This file is part of Telegram Desktop.
// For license and copyright information see https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL.

use std::ffi::c_void;

#[repr(C)]
pub struct Span {
    offset: i64,
    count: i64,
}

impl Span {
    const EMPTY: Self = Self {
        offset: 0,
        count: 0,
    };
    const FAILED: Self = Self {
        offset: 0,
        count: -1,
    };
}

#[no_mangle]
pub extern "C" fn tdesktop_video_audio_mix_seed(
    skip: i64,
    timestamp: i64,
    has_timestamp: bool,
) -> i64 {
    if has_timestamp {
        skip.wrapping_sub(timestamp).max(0)
    } else {
        0
    }
}

#[no_mangle]
pub unsafe extern "C" fn tdesktop_video_audio_mix_decoded(
    skip_remaining: *mut i64,
    samples: i64,
    segment: i64,
    pushed: i64,
    looping: bool,
) -> Span {
    let offset = (*skip_remaining).min(samples);
    *skip_remaining -= offset;
    let count = samples - offset;
    Span {
        offset,
        count: if looping && segment > 0 {
            count.min(segment - pushed)
        } else {
            count
        },
    }
}

#[no_mangle]
pub extern "C" fn tdesktop_video_audio_mix_rewind(
    segment: i64,
    pushed: i64,
    looping: bool,
) -> bool {
    looping && segment > 0 && pushed >= segment
}

#[no_mangle]
pub unsafe extern "C" fn tdesktop_video_audio_mix_pad_at_eof(
    padding: *mut i64,
    segment: i64,
    pushed: i64,
    looping: bool,
) -> bool {
    if looping && pushed > 0 {
        *padding = (segment - pushed).max(0);
        true
    } else {
        false
    }
}

#[no_mangle]
pub extern "C" fn tdesktop_video_audio_mix_silence(padding: i64, rate: i32) -> i64 {
    padding.min(i64::from(rate))
}

#[no_mangle]
pub unsafe extern "C" fn tdesktop_video_audio_mix_silence_written(
    padding: *mut i64,
    pushed: *mut i64,
    count: i64,
) -> bool {
    *pushed += count;
    *padding -= count;
    *padding > 0
}

#[no_mangle]
pub unsafe extern "C" fn tdesktop_video_audio_mix_reset(
    skip: i64,
    skip_remaining: *mut i64,
    pushed: *mut i64,
    padding: *mut i64,
    seeded: *mut bool,
    eof: *mut bool,
) {
    *skip_remaining = skip;
    *seeded = false;
    *pushed = 0;
    *padding = 0;
    *eof = false;
}

#[no_mangle]
pub unsafe extern "C" fn tdesktop_video_audio_mix_prepare(
    pts: i64,
    samples: i32,
    start: i64,
    limit: i64,
    consumed: *mut i64,
    context: *mut c_void,
    size: unsafe extern "C" fn(*mut c_void) -> i64,
    skip: unsafe extern "C" fn(*mut c_void, i64) -> bool,
    flushed: unsafe extern "C" fn(*mut c_void) -> bool,
    decode: unsafe extern "C" fn(*mut c_void) -> bool,
) -> Span {
    let end = if limit != 0 {
        start.wrapping_add(limit)
    } else {
        i64::MAX
    };
    let from = pts.max(start);
    let till = pts.wrapping_add(i64::from(samples)).min(end);
    if from >= till {
        return Span::EMPTY;
    }

    let wanted = from - start;
    while *consumed < wanted {
        let available = size(context);
        if available > 0 {
            let drop = available.min(wanted - *consumed);
            if !skip(context, drop) {
                return Span::FAILED;
            }
            *consumed += drop;
        } else if flushed(context) {
            return Span::EMPTY;
        } else if !decode(context) {
            return Span::FAILED;
        }
    }

    let needed = till - from;
    while size(context) < needed && !flushed(context) {
        if !decode(context) {
            return Span::FAILED;
        }
    }
    Span {
        offset: from - pts,
        count: needed.min(size(context)).max(0),
    }
}

#[no_mangle]
pub unsafe extern "C" fn tdesktop_video_audio_mix_plane(
    destination: *mut f32,
    source: *const f32,
    offset: i32,
    count: i32,
    gain: f32,
) {
    // The caller supplies separate FFmpeg frames, with count samples per
    // source plane and offset + count samples per destination plane.
    let destination =
        std::slice::from_raw_parts_mut(destination.add(offset as usize), count as usize);
    let source = std::slice::from_raw_parts(source, count as usize);
    for (dst, src) in destination.iter_mut().zip(source) {
        *dst = (*dst + *src * gain).clamp(-1.0, 1.0);
    }
}
