use std::collections::HashMap;
use std::ffi::c_void;
use std::slice;

type RequestKey = (u8, u64, i64);

#[derive(Default)]
pub struct Requests {
    pending: HashMap<RequestKey, i32>,
}

#[no_mangle]
pub extern "C" fn td_poll_requests_new() -> *mut Requests {
    Box::into_raw(Box::new(Requests::default()))
}

#[no_mangle]
pub unsafe extern "C" fn td_poll_requests_drop(requests: *mut Requests) {
    drop(unsafe { Box::from_raw(requests) });
}

// The owner stays live for the synchronous callback. The callback may reenter
// any request path, so no reference to the map may survive the call.
#[no_mangle]
pub unsafe extern "C" fn td_poll_requests_start(
    requests: *mut Requests,
    kind: u8,
    peer: u64,
    message: i64,
    context: *mut c_void,
    send: extern "C" fn(*mut c_void, *mut i32) -> bool,
) {
    let key = (kind, peer, message);
    if unsafe { (*requests).pending.contains_key(&key) } {
        return;
    }
    let mut request = 0;
    if send(context, &mut request) {
        // The original emplace keeps the first ID if a nested send won.
        unsafe { (*requests).pending.entry(key).or_insert(request) };
    }
}

#[no_mangle]
pub unsafe extern "C" fn td_poll_requests_finish(
    requests: *mut Requests,
    kind: u8,
    peer: u64,
    message: i64,
) {
    unsafe { (*requests).pending.remove(&(kind, peer, message)) };
}

#[repr(u8)]
pub enum VoteAction {
    None,
    ShowSending,
    ClearChosen,
}

#[no_mangle]
pub extern "C" fn td_poll_request_vote(
    options_empty: bool,
    poll: *const c_void,
    voted: extern "C" fn(*const c_void) -> bool,
) -> VoteAction {
    if poll.is_null() {
        VoteAction::None
    } else if !options_empty {
        VoteAction::ShowSending
    } else if voted(poll) {
        VoteAction::ClearChosen
    } else {
        VoteAction::None
    }
}

#[repr(u8)]
pub enum Restriction {
    None,
    Recent,
    Subscribers,
    Countries,
}

#[no_mangle]
pub unsafe extern "C" fn td_poll_request_restriction(
    folded: *const u8,
    size: usize,
) -> Restriction {
    if size == 0 {
        return Restriction::None;
    }
    let folded = unsafe { slice::from_raw_parts(folded, size) };
    let matches = |patterns: &[&str]| {
        patterns.iter().any(|pattern| {
            folded
                .windows(pattern.len())
                .any(|window| window == pattern.as_bytes())
        })
    };
    if matches(&[
        "subscribers_too_recent",
        "subscriber_too_recent",
        "joined_too_recently",
        "24_hours",
    ]) {
        Restriction::Recent
    } else if matches(&[
        "subscribers_only",
        "poll_member_restricted",
        "subscriber_required",
        "subscriber_only",
    ]) {
        Restriction::Subscribers
    } else if matches(&["countries_iso2", "country_restricted", "country_iso2"]) {
        Restriction::Countries
    } else {
        Restriction::None
    }
}

#[no_mangle]
pub extern "C" fn td_poll_request_stats_allowed(regular: bool, has_poll: bool) -> bool {
    regular && has_poll
}

#[no_mangle]
pub extern "C" fn td_poll_request_stats_load_graph(resolved: bool, has_token: bool) -> bool {
    !resolved && has_token
}
