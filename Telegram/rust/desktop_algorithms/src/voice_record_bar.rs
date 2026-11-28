// Private ABI shared with voice_record_bar_bridge.h.
#[repr(u8)]
pub enum Hold {
    Ignore,
    Press,
    Release,
}

#[repr(u8)]
pub enum Lock {
    Ignore,
    Animate,
    SetProgress,
}

#[repr(u8)]
pub enum LockClick {
    Ignore,
    Resume,
    Pause,
}

#[repr(u8)]
pub enum Stop {
    Ignore,
    Listen,
    Send,
    Cancel,
}

#[no_mangle]
pub extern "C" fn tdesktop_voice_bar_hold(
    record_button: bool,
    recording: bool,
    animating: bool,
    locked: bool,
    press: bool,
) -> Hold {
    if !record_button || recording || animating || locked {
        Hold::Ignore
    } else if press {
        Hold::Press
    } else {
        Hold::Release
    }
}

#[no_mangle]
pub extern "C" fn tdesktop_voice_bar_lock(
    hidden: bool,
    animating: bool,
    current: f64,
    requested: f64,
) -> Lock {
    if hidden || current == 1.0 || animating || current == requested {
        Lock::Ignore
    } else if current == 0.0 && requested > 0.3 {
        Lock::Animate
    } else {
        Lock::SetProgress
    }
}

#[no_mangle]
pub extern "C" fn tdesktop_voice_bar_lock_click(listening: bool, stop_state: bool) -> LockClick {
    if listening {
        LockClick::Resume
    } else if stop_state {
        LockClick::Pause
    } else {
        LockClick::Ignore
    }
}

#[no_mangle]
pub extern "C" fn tdesktop_voice_bar_recording(recording: bool, paused: bool) -> bool {
    recording && !paused
}

#[no_mangle]
pub extern "C" fn tdesktop_voice_bar_stop(hidden: bool, send: bool, pause_instead: bool) -> Stop {
    if send && pause_instead {
        Stop::Listen
    } else if send {
        Stop::Send
    } else if hidden {
        Stop::Ignore
    } else {
        Stop::Cancel
    }
}

#[no_mangle]
pub extern "C" fn tdesktop_voice_bar_confirm_send(discard_open: bool, ready: bool) -> bool {
    !discard_open && ready
}

#[no_mangle]
pub extern "C" fn tdesktop_voice_bar_confirm_discard(active: bool, animating: bool) -> bool {
    active && !animating
}
