use crate::editor_video_clip::tdesktop_editor_video_clip_sounding;
use std::ffi::c_void;

#[no_mangle]
pub extern "C" fn tdesktop_editor_scene_single_selection(count: usize) -> bool {
    count == 1
}

#[no_mangle]
pub extern "C" fn tdesktop_editor_scene_media_changed(
    previous: *const c_void,
    current: *const c_void,
) -> bool {
    previous != current
}

#[no_mangle]
pub extern "C" fn tdesktop_editor_scene_apply_sound(
    clip: *const c_void,
    selected: *const c_void,
    enabled: bool,
) -> bool {
    !clip.is_null() && ((clip == selected) == enabled)
}

#[no_mangle]
pub extern "C" fn tdesktop_editor_scene_audio_sounding(has_audio: bool, volume: f64) -> bool {
    tdesktop_editor_video_clip_sounding(has_audio, volume)
}

#[no_mangle]
pub extern "C" fn tdesktop_editor_scene_eligible_clip(has_clip: bool, normal: bool) -> bool {
    has_clip && normal
}

#[no_mangle]
pub extern "C" fn tdesktop_editor_scene_discard_audio(has_audio: bool, empty: bool) -> bool {
    has_audio && empty
}

#[no_mangle]
pub extern "C" fn tdesktop_editor_scene_change_audio_selection(
    requested: bool,
    has_audio: bool,
    selected: bool,
) -> bool {
    (!requested || has_audio) && requested != selected
}

#[no_mangle]
pub extern "C" fn tdesktop_editor_scene_change_duration_link(
    current: bool,
    requested: bool,
) -> bool {
    current != requested
}

#[no_mangle]
pub extern "C" fn tdesktop_editor_scene_unlink_durations(linked: bool, can_equalize: bool) -> bool {
    linked && !can_equalize
}

#[no_mangle]
pub extern "C" fn tdesktop_editor_scene_positive_duration(duration: i64) -> bool {
    duration > 0
}

#[no_mangle]
pub extern "C" fn tdesktop_editor_scene_shortest_loop(shortest: i64, duration: i64) -> i64 {
    if duration > 0 && (shortest == 0 || duration < shortest) {
        duration
    } else {
        shortest
    }
}

#[no_mangle]
pub extern "C" fn tdesktop_editor_scene_limit_duration(
    shortest: i64,
    duration: i64,
    from: i64,
) -> i64 {
    shortest.min(duration.wrapping_sub(from))
}

#[no_mangle]
pub extern "C" fn tdesktop_editor_scene_trim_end(from: i64, length: i64) -> i64 {
    from.wrapping_add(length)
}
