use std::slice;

const FINE_PER_SECOND: i32 = 50;
const MAX_FINE_SPANS: usize = 100_000;

#[derive(Default)]
pub struct LoadedWaveform {
    fine: Vec<u16>,
    peak: u16,
    in_span: u64,
    span_size: u64,
}

fn scaled_peak(sum: u64, count: usize) -> u32 {
    ((sum as f64 * 1.8 / count as f64) as u32).max(2500)
}

#[no_mangle]
pub extern "C" fn tg_waveform_load_new() -> *mut LoadedWaveform {
    Box::into_raw(Box::default())
}

#[no_mangle]
pub unsafe extern "C" fn tg_waveform_load_free(state: *mut LoadedWaveform) {
    drop(Box::from_raw(state));
}

#[no_mangle]
pub unsafe extern "C" fn tg_waveform_load_push(
    state: &mut LoadedWaveform,
    samples: *const i16,
    count: usize,
    rate: i32,
) {
    if state.span_size == 0 {
        state.span_size = (rate / FINE_PER_SECOND).max(1) as u64;
    }
    for &sample in slice::from_raw_parts(samples, count) {
        state.peak = state.peak.max(sample.unsigned_abs());
        state.in_span += 1;
        if state.in_span < state.span_size {
            continue;
        }
        if state.fine.len() < MAX_FINE_SPANS {
            state.fine.push(state.peak);
            state.peak = 0;
            state.in_span = 0;
        } else {
            for index in 0..MAX_FINE_SPANS / 2 {
                state.fine[index] = state.fine[2 * index].max(state.fine[2 * index + 1]);
            }
            // The current span carries on at the doubled span size.
            state.fine.truncate(MAX_FINE_SPANS / 2);
            state.span_size *= 2;
        }
    }
}

#[no_mangle]
pub extern "C" fn tg_waveform_load_prepare(state: &mut LoadedWaveform, read: bool) -> bool {
    if state.in_span != 0 && state.fine.len() < MAX_FINE_SPANS {
        state.fine.push(state.peak);
    }
    !state.fine.is_empty() && (read || state.fine.len() >= FINE_PER_SECOND as usize)
}

#[no_mangle]
pub unsafe extern "C" fn tg_waveform_load_finish(
    state: &mut LoadedWaveform,
    bars: *mut u16,
    count: usize,
) -> u16 {
    let bars = slice::from_raw_parts_mut(bars, count);
    let total = state.fine.len() as u64;
    let mut sum = 0;
    for (index, bar) in bars.iter_mut().enumerate() {
        let from = index as u64 * total / count as u64;
        let till = ((index as u64 + 1) * total / count as u64).max(from + 1);
        *bar = state.fine[from as usize..till as usize]
            .iter()
            .copied()
            .max()
            .unwrap_or_default();
        sum += u64::from(*bar);
    }

    let peak = scaled_peak(sum, count).min(u32::from(u16::MAX)) as u16;
    for bar in bars {
        *bar = (*bar).min(peak);
    }
    peak
}

#[derive(Default)]
pub struct CaptureWaveform {
    spans: Vec<u8>,
    peak: u16,
    in_span: i32,
}

#[no_mangle]
pub extern "C" fn tg_waveform_capture_new() -> *mut CaptureWaveform {
    Box::into_raw(Box::default())
}

#[no_mangle]
pub unsafe extern "C" fn tg_waveform_capture_free(state: *mut CaptureWaveform) {
    drop(Box::from_raw(state));
}

#[no_mangle]
pub extern "C" fn tg_waveform_capture_reset(state: &mut CaptureWaveform) {
    state.spans.clear();
    state.peak = 0;
    state.in_span = 0;
}

#[no_mangle]
pub unsafe extern "C" fn tg_waveform_capture_push(
    state: &mut CaptureWaveform,
    samples: *mut i16,
    count: usize,
    position: i32,
    skip: i32,
    fade: i32,
    span_size: i32,
) {
    let samples = slice::from_raw_parts_mut(samples, count);
    let coefficient = 1.0 / f64::from(fade);
    let mut fade_index = i64::from(position) - i64::from(skip);
    for sample in samples {
        if fade_index < 0 {
            *sample = 0;
        } else if fade_index < i64::from(fade) {
            *sample = (fade_index as f64 * coefficient * f64::from(*sample)).round() as i16;
        }
        fade_index += 1;
        state.peak = state.peak.max(sample.unsigned_abs());
        state.in_span += 1;
        if state.in_span == span_size {
            state.spans.push((state.peak / 256) as u8);
            state.peak = 0;
            state.in_span = 0;
        }
    }
}

#[no_mangle]
pub unsafe extern "C" fn tg_waveform_capture_finish(
    state: &CaptureWaveform,
    output: *mut i8,
    count: usize,
) -> bool {
    let total = state.spans.len();
    if total < count {
        return false;
    }

    let mut peaks = Vec::with_capacity(count);
    let mut peak = 0;
    let mut accumulated = 0;
    for &span in &state.spans {
        peak = peak.max(u16::from(span) * 256);
        accumulated += count;
        if accumulated >= total {
            accumulated -= total;
            peaks.push(peak);
            peak = 0;
        }
    }

    // The C++ capture normalizer assigned the scaled peak back to uint16.
    let peak = u32::from(scaled_peak(peaks.iter().map(|&p| u64::from(p)).sum(), count) as u16);
    for (bar, value) in slice::from_raw_parts_mut(output, count)
        .iter_mut()
        .zip(peaks)
    {
        *bar = (u32::from(value).min(peak) * 31 / peak).min(31) as i8;
    }
    true
}

#[no_mangle]
pub unsafe extern "C" fn tg_waveform_capture_level(
    samples: *const i16,
    count: usize,
    position: i32,
    skip: i32,
    fade: i32,
    mut peak: u16,
) -> u16 {
    let skip = i64::from(skip);
    let fade = i64::from(fade);
    for (index, &sample) in slice::from_raw_parts(samples, count).iter().enumerate() {
        let position = i64::from(position) + index as i64;
        if position > skip {
            let mut value = sample.unsigned_abs();
            if position < skip + fade {
                value = (f64::from(value) * (position - skip) as f64 / fade as f64).round() as u16;
            }
            peak = peak.max(value);
        }
    }
    peak
}

#[no_mangle]
pub unsafe extern "C" fn tg_waveform_capture_fade_out(samples: *mut i16, count: usize) {
    let coefficient = 1.0 / count as f64;
    for (index, sample) in slice::from_raw_parts_mut(samples, count)
        .iter_mut()
        .rev()
        .enumerate()
    {
        *sample = (index as f64 * coefficient * f64::from(*sample)).round() as i16;
    }
}
