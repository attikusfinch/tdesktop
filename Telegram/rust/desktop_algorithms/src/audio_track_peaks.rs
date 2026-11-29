use std::ffi::c_void;
use std::slice;

#[repr(C)]
pub struct PeakState {
    samples: i32,
    value: u16,
}

// The C++ emitter appends to a vector and can throw on allocation failure.
#[no_mangle]
pub unsafe extern "C-unwind" fn tdesktop_audio_track_push_peaks(
    state: &mut PeakState,
    data: *const c_void,
    size: usize,
    sixteen_bit: bool,
    samples_per_peak: i32,
    context: *mut c_void,
    emit: extern "C-unwind" fn(*mut c_void, u16),
) {
    let data = slice::from_raw_parts(data.cast::<u8>(), size);
    let mut accumulate = |sample| {
        state.value = state.value.max(sample);
        state.samples += 1;
        if state.samples >= samples_per_peak {
            state.samples -= samples_per_peak;
            emit(context, state.value);
            state.value = 0;
        }
    };

    if sixteen_bit {
        for pair in data.chunks_exact(2) {
            accumulate(i16::from_ne_bytes([pair[0], pair[1]]).unsigned_abs());
        }
    } else {
        for &sample in data {
            accumulate(((i16::from(sample) - 0x80) * 0x100).unsigned_abs());
        }
    }
}

#[no_mangle]
pub unsafe extern "C" fn tdesktop_audio_track_peak_at(
    active: bool,
    peaks: *const u16,
    count: usize,
    minimum: u16,
    maximum: u16,
    samples_count: i64,
    frames_per_peak: i32,
    position: i64,
    when: i64,
    updated_at: i64,
    rate: i32,
) -> f64 {
    if !active || samples_count == 0 || count == 0 || minimum == maximum || frames_per_peak == 0 {
        return 0.0;
    }

    let sample =
        (position + (when - updated_at) * i64::from(rate) / 1000).rem_euclid(samples_count);
    let index = (sample / i64::from(frames_per_peak)) as usize % count;
    let peak = *peaks.add(index);
    f64::from(i32::from(peak) - i32::from(minimum))
        / f64::from(i32::from(maximum) - i32::from(minimum))
}

#[no_mangle]
pub extern "C" fn tdesktop_audio_track_can_play(failed: bool, empty: bool) -> bool {
    !failed && !empty
}

#[no_mangle]
pub extern "C" fn tdesktop_audio_track_use_volume_override(volume: f64) -> bool {
    volume > 0.0
}

#[repr(i32)]
pub enum SourceAction {
    None,
    Update,
    Reattach,
}

#[no_mangle]
pub extern "C" fn tdesktop_audio_track_source_action(
    active: bool,
    has_source: bool,
) -> SourceAction {
    if !active {
        SourceAction::None
    } else if has_source {
        SourceAction::Update
    } else {
        SourceAction::Reattach
    }
}
