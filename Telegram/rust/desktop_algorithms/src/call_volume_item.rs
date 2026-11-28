// Private ABI shared with volume_item_bridge.h.
const MAX_PERCENT: f64 = 200.0;

#[repr(C)]
pub struct Thresholds {
    quiet: f32,
    medium: f32,
    loud: f32,
}

#[repr(C)]
pub struct Progress {
    muted: bool,
    change_volume: bool,
}

#[repr(u8)]
pub enum Finish {
    Mute,
    Restore,
    Unmute,
    ChangeVolume,
}

#[repr(u8)]
pub enum ParticipantUpdate {
    MuteOnly,
    Reconcile,
    ApplyCloud,
}

#[repr(C)]
pub struct Color {
    from: u32,
    to: u32,
    progress: f64,
}

#[no_mangle]
pub extern "C" fn tdesktop_call_volume_thresholds() -> Thresholds {
    Thresholds {
        quiet: 10.0 / MAX_PERCENT as f32,
        medium: 50.0 / MAX_PERCENT as f32,
        loud: 150.0 / MAX_PERCENT as f32,
    }
}

#[no_mangle]
pub extern "C" fn tdesktop_call_volume_initial_arc(volume: i32, max: i32) -> f32 {
    volume as f32 / max as f32
}

#[no_mangle]
pub extern "C" fn tdesktop_call_volume_progress(value: f64) -> Progress {
    Progress {
        muted: value == 0.0,
        change_volume: value > 0.0,
    }
}

#[no_mangle]
pub extern "C" fn tdesktop_call_volume_finish(cloud_muted: bool, muted: bool) -> Finish {
    match (cloud_muted, muted) {
        (false, true) => Finish::Mute,
        (true, true) => Finish::Restore,
        (true, false) => Finish::Unmute,
        (false, false) => Finish::ChangeVolume,
    }
}

/// # Safety
/// `waiting` must point to the corresponding live widget field for this call.
#[no_mangle]
pub unsafe extern "C" fn tdesktop_call_volume_participant(
    volume: i32,
    waiting: *const bool,
) -> ParticipantUpdate {
    if volume == 0 {
        ParticipantUpdate::MuteOnly
    } else if unsafe { *waiting } {
        ParticipantUpdate::Reconcile
    } else {
        ParticipantUpdate::ApplyCloud
    }
}

/// # Safety
/// `cloud` must point to the corresponding live widget field for this call.
#[no_mangle]
pub unsafe extern "C" fn tdesktop_call_volume_reconcile(
    local: f64,
    incoming: i32,
    cloud: *const i32,
) -> bool {
    local != f64::from(incoming) && unsafe { *cloud == incoming }
}

#[no_mangle]
pub extern "C" fn tdesktop_call_volume_cloud_changed(previous: i32, next: i32) -> bool {
    previous != next
}

#[no_mangle]
pub extern "C" fn tdesktop_call_volume_displayed(volume: i32, muted: bool) -> i32 {
    if muted {
        0
    } else {
        volume
    }
}

/// # Safety
/// `can_mute` must point to the corresponding live widget field for this call.
#[no_mangle]
pub unsafe extern "C" fn tdesktop_call_volume_adjust(value: f64, can_mute: *const bool) -> f64 {
    for percent in [25.0, 50.0, 75.0, 100.0, 125.0, 150.0, 175.0] {
        let center = percent / MAX_PERCENT;
        let tolerance = if percent == 100.0 { 10.0 } else { 2.0 } / MAX_PERCENT;
        if value > center - tolerance && value < center + tolerance {
            return center;
        }
    }
    // The caller passes its live flag for the unsnapped path.
    let minimum = 1.0 / MAX_PERCENT;
    if !unsafe { *can_mute } && value < minimum {
        minimum
    } else {
        value
    }
}

#[no_mangle]
pub extern "C" fn tdesktop_call_volume_percent(value: f64) -> f64 {
    value * MAX_PERCENT
}

#[no_mangle]
pub extern "C" fn tdesktop_call_volume_scaled(value: f64, max: i32) -> f64 {
    value * f64::from(max)
}

#[no_mangle]
pub extern "C" fn tdesktop_call_volume_ratio(volume: i32, max: i32) -> f64 {
    f64::from(volume) / f64::from(max)
}

#[no_mangle]
pub extern "C" fn tdesktop_call_volume_color(value: f64) -> Color {
    let value = value.clamp(0.0, 1.0);
    let (from, to, progress) = if value < 0.25 {
        (0xF66464, 0xD0B738, value / 0.25)
    } else if value < 0.5 {
        (0xD0B738, 0x24CD80, (value - 0.25) / 0.25)
    } else {
        (0x24CD80, 0x3BBCEC, (value - 0.5) / 0.5)
    };
    Color { from, to, progress }
}
