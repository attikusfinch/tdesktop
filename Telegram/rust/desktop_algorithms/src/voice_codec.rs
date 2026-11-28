use std::slice;

#[no_mangle]
pub unsafe extern "C" fn tg_voice_waveform_decode(
    input: *const u8,
    input_len: usize,
    output: *mut i8,
    output_len: usize,
) {
    let input = slice::from_raw_parts(input, input_len);
    let output = slice::from_raw_parts_mut(output, output_len);
    let mut bits = 0u16;
    let mut available = 0;
    let mut values = output.iter_mut();
    for &byte in input {
        bits |= u16::from(byte) << available;
        available += 8;
        while available >= 5 {
            *values.next().unwrap() = (bits & 31) as i8;
            bits >>= 5;
            available -= 5;
        }
    }
}

#[no_mangle]
pub unsafe extern "C" fn tg_voice_waveform_encode(
    input: *const i8,
    input_len: usize,
    output: *mut u8,
    output_len: usize,
) {
    let input = slice::from_raw_parts(input, input_len);
    let output = slice::from_raw_parts_mut(output, output_len);
    let mut bits = 0u16;
    let mut available = 0;
    let mut bytes = output.iter_mut();
    for &value in input {
        bits |= (u16::from(value as u8) & 31) << available;
        available += 5;
        if available >= 8 {
            *bytes.next().unwrap() = bits as u8;
            bits >>= 8;
            available -= 8;
        }
    }
    if available != 0 {
        *bytes.next().unwrap() = bits as u8;
    }
}

pub struct DurationWaveform {
    expected_bytes: u64,
    target_bars: usize,
    processed_bytes: u64,
    phase: u64,
    peak: u16,
    peaks: Vec<u16>,
}

#[no_mangle]
pub extern "C" fn tg_voice_counter_new(
    expected_bytes: u64,
    target_bars: usize,
) -> *mut DurationWaveform {
    Box::into_raw(Box::new(DurationWaveform {
        expected_bytes,
        target_bars,
        processed_bytes: 0,
        phase: 0,
        peak: 0,
        peaks: Vec::with_capacity(target_bars),
    }))
}

#[no_mangle]
pub unsafe extern "C" fn tg_voice_counter_free(state: *mut DurationWaveform) {
    drop(Box::from_raw(state));
}

impl DurationWaveform {
    fn push_sample(&mut self, magnitude: u16) {
        self.peak = self.peak.max(magnitude);
        // Each interleaved scalar sample advances the phase against a byte
        // budget derived from the duration and the full frame size.
        self.phase += self.target_bars as u64;
        if self.phase >= self.expected_bytes {
            self.phase -= self.expected_bytes;
            self.peaks.push(self.peak);
            self.peak = 0;
        }
    }
}

#[no_mangle]
pub unsafe extern "C" fn tg_voice_counter_push(
    state: &mut DurationWaveform,
    data: *const u8,
    len: usize,
    sample_bytes: u8,
) -> bool {
    let data = slice::from_raw_parts(data, len);
    match sample_bytes {
        1 => {
            for &sample in data {
                state.push_sample((i16::from(sample) - 128).unsigned_abs() * 256);
            }
        }
        2 => {
            // An incomplete scalar at the end of a read still counts toward
            // the byte budget, but does not carry over to the next read.
            for pair in data.chunks_exact(2) {
                state.push_sample(i16::from_ne_bytes([pair[0], pair[1]]).unsigned_abs());
            }
        }
        _ => {}
    }
    // Process the entire read, including any bytes past the duration budget.
    state.processed_bytes += len as u64;
    state.processed_bytes < state.expected_bytes
}

#[no_mangle]
pub extern "C" fn tg_voice_counter_finish(state: &mut DurationWaveform) -> usize {
    if state.phase > 0 && state.peaks.len() < state.target_bars {
        state.peaks.push(state.peak);
    }
    state.peaks.len()
}

#[no_mangle]
pub unsafe extern "C" fn tg_voice_counter_write(state: &DurationWaveform, output: *mut i8) {
    let output = slice::from_raw_parts_mut(output, state.peaks.len());
    let sum: u64 = state.peaks.iter().map(|&peak| u64::from(peak)).sum();
    let ceiling = ((sum as f64 * 1.8 / state.peaks.len() as f64) as u32).max(2500);
    for (bar, &peak) in output.iter_mut().zip(&state.peaks) {
        *bar = (u32::from(peak).min(ceiling) * 31 / ceiling) as i8;
    }
}
