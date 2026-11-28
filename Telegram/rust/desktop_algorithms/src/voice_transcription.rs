// Private ABI shared with api_transcribes_bridge.h.
use std::ffi::c_void;

#[no_mangle]
pub extern "C" fn tdesktop_transcribe_group_free(level: i32, minimum: i32) -> bool {
    level >= minimum
}

#[no_mangle]
pub extern "C" fn tdesktop_transcribe_trials_supported(count: i32, until: i32) -> bool {
    count > 0 || until > 0
}

#[no_mangle]
pub extern "C" fn tdesktop_transcribe_read_trial_config(cached: i32) -> bool {
    cached < 0
}

#[no_mangle]
pub extern "C" fn tdesktop_transcribe_configured_count(count: i32) -> i32 {
    count.max(0)
}

#[no_mangle]
pub extern "C" fn tdesktop_transcribe_duration_ms(seconds: i32) -> i32 {
    seconds.wrapping_mul(1000)
}

#[no_mangle]
pub extern "C" fn tdesktop_transcribe_trial_changed(current: i32, supplied: i32) -> bool {
    current != supplied
}

#[no_mangle]
pub extern "C" fn tdesktop_transcribe_can_request(history_entry: bool, local: bool) -> bool {
    history_entry && !local
}

#[no_mangle]
pub extern "C" fn tdesktop_transcribe_toggle(request: i32, shown: &mut bool) -> bool {
    if request != 0 {
        return false;
    }
    *shown = !*shown;
    true
}

#[no_mangle]
pub extern "C" fn tdesktop_transcribe_toggle_summary(premium_required: bool, shown: &mut bool) {
    *shown = !premium_required && !*shown;
}

#[no_mangle]
pub extern "C" fn tdesktop_transcribe_start(
    request: i32,
    request_id: &mut i32,
    shown: &mut bool,
    failed: &mut bool,
    pending: &mut bool,
) {
    *request_id = request;
    *shown = true;
    *failed = false;
    *pending = false;
}

#[no_mangle]
pub extern "C" fn tdesktop_transcribe_clear_request(request_id: &mut i32) {
    *request_id = 0;
}

#[no_mangle]
pub extern "C" fn tdesktop_transcribe_fail(
    request_id: &mut i32,
    pending: &mut bool,
    failed: &mut bool,
) {
    *request_id = 0;
    *pending = false;
    *failed = true;
}

#[no_mangle]
pub extern "C" fn tdesktop_transcribe_latch_error(matched: bool, flag: &mut bool) {
    if matched {
        *flag = true;
    }
}

#[no_mangle]
pub extern "C" fn tdesktop_transcribe_summary_request(
    active: bool,
    request: i32,
    request_id: &mut i32,
    shown: &mut bool,
    loading: &mut bool,
) {
    *request_id = request;
    *shown = active;
    *loading = active;
}

#[no_mangle]
pub extern "C" fn tdesktop_transcribe_finish_summary(
    request_id: &mut i32,
    loading: &mut bool,
    premium_required: &mut bool,
) {
    *request_id = 0;
    *loading = false;
    *premium_required = false;
}

#[no_mangle]
pub extern "C" fn tdesktop_transcribe_notify(
    roundview: bool,
    context: *mut c_void,
    notify: extern "C" fn(*mut c_void, bool),
) {
    if roundview {
        notify(context, true);
    }
    notify(context, false);
}
