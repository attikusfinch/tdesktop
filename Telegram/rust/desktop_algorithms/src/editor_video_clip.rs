#[derive(PartialEq, Eq)]
#[repr(C)]
pub struct Trim {
    from: i64,
    till: i64,
}

#[no_mangle]
pub extern "C" fn tdesktop_editor_video_clip_trim(mut trim: Trim, duration: i64) -> Trim {
    if duration > 0 {
        trim.from = trim.from.clamp(0, duration);
        trim.till = if trim.till > 0 {
            trim.till.clamp(trim.from, duration)
        } else {
            0
        };
    }
    trim
}

#[no_mangle]
pub extern "C" fn tdesktop_editor_video_clip_loop_duration(trim: Trim, duration: i64) -> i64 {
    if duration <= 0 {
        return 0;
    }
    let till = if trim.till > trim.from {
        trim.till
    } else {
        duration
    };
    till - trim.from
}

#[no_mangle]
pub extern "C" fn tdesktop_editor_video_clip_volume(volume: f64) -> f64 {
    volume.clamp(0.0, 1.0)
}

#[no_mangle]
pub extern "C" fn tdesktop_editor_video_clip_sounding(has_audio: bool, volume: f64) -> bool {
    has_audio && volume > 0.0
}

#[no_mangle]
pub extern "C" fn tdesktop_editor_video_clip_sound_enabled(enabled: bool, has_audio: bool) -> bool {
    enabled && has_audio
}

#[no_mangle]
pub extern "C" fn tdesktop_editor_video_clip_at_initial_state(
    initial_trim: Trim,
    initial_volume: f64,
    current_trim: Trim,
    current_volume: f64,
    duration: i64,
) -> bool {
    if (initial_volume - current_volume).abs() > 0.01 {
        return false;
    }
    let is_untrimmed =
        |trim: &Trim| trim.from == 0 && (trim.till == 0 || (duration > 0 && trim.till >= duration));
    (is_untrimmed(&initial_trim) && is_untrimmed(&current_trim)) || initial_trim == current_trim
}

#[no_mangle]
pub extern "C" fn tdesktop_editor_video_clip_background_locked(
    background: bool,
    locked: bool,
) -> bool {
    background && locked
}
