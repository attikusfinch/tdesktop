use std::ffi::c_void;

const REQUEST_INTERVAL: i64 = 5 * 60 * 1000;

#[no_mangle]
pub extern "C" fn tdesktop_sponsored_request_interval() -> i64 {
    REQUEST_INTERVAL
}

#[no_mangle]
pub extern "C" fn tdesktop_sponsored_request_fresh(received: i64, now: i64) -> bool {
    received > 0 && received + REQUEST_INTERVAL > now
}

#[no_mangle]
pub extern "C" fn tdesktop_sponsored_request_blocked(
    pending: bool,
    received: i64,
    now: i64,
) -> bool {
    pending || tdesktop_sponsored_request_fresh(received, now)
}

#[no_mangle]
pub extern "C" fn tdesktop_sponsored_request_expired(
    pending: bool,
    received: i64,
    now: i64,
) -> bool {
    !pending && received + REQUEST_INTERVAL <= now
}

#[no_mangle]
pub extern "C" fn tdesktop_sponsored_video_cached(
    count: usize,
    index: usize,
    left_till_show: i64,
) -> bool {
    count == 0 || index < count || left_till_show > 0
}

#[repr(u8)]
pub enum Placement {
    Append = 1,
    Inject,
    TopBar,
}

#[no_mangle]
pub extern "C" fn tdesktop_sponsored_placement(has_spacing: bool, channel: bool) -> Placement {
    if has_spacing {
        Placement::Inject
    } else if channel {
        Placement::Append
    } else {
        Placement::TopBar
    }
}

#[no_mangle]
pub unsafe extern "C" fn tdesktop_sponsored_find(
    count: usize,
    context: *const c_void,
    matches: unsafe extern "C" fn(*const c_void, usize) -> bool,
) -> usize {
    (0..count)
        .find(|&index| unsafe { matches(context, index) })
        .unwrap_or(count)
}

#[repr(u8)]
pub enum Append {
    Exhausted,
    Loading,
    Ready,
}

#[no_mangle]
pub extern "C" fn tdesktop_sponsored_append_allowed(
    exhausted: bool,
    posts_between: i32,
    fresh: bool,
) -> bool {
    !exhausted && fresh && posts_between == 0
}

#[no_mangle]
pub extern "C" fn tdesktop_sponsored_append_action(found: bool, preloading: bool) -> Append {
    if !found {
        Append::Exhausted
    } else if preloading {
        Append::Loading
    } else {
        Append::Ready
    }
}

#[no_mangle]
pub extern "C" fn tdesktop_sponsored_inject_allowed(
    posts_between: i32,
    count: usize,
    injected: usize,
) -> bool {
    posts_between != 0 && count != injected
}

#[repr(u8)]
pub enum Position {
    Unavailable,
    End,
    After,
}

#[no_mangle]
pub unsafe extern "C" fn tdesktop_sponsored_position(
    posts_between: *const i32,
    between_height: i32,
    injected_count: *const usize,
    context: *mut c_void,
    advance: unsafe extern "C" fn(*mut c_void, *mut i32) -> bool,
) -> Position {
    let mut count = 0;
    let mut height = 0;
    while count < unsafe { *posts_between } || height < between_height {
        let mut next_height = 0;
        if !unsafe { advance(context, &mut next_height) } {
            return if unsafe { *injected_count } != 0 {
                Position::Unavailable
            } else {
                Position::End
            };
        }
        count += 1;
        height += next_height;
    }
    Position::After
}

#[no_mangle]
pub extern "C" fn tdesktop_sponsored_click_flags(media: bool, fullscreen: bool) -> u8 {
    u8::from(media) | (u8::from(fullscreen) << 1)
}

#[repr(u8)]
pub enum ReportOption {
    Send,
    Erase,
    Silence,
}

#[no_mangle]
pub extern "C" fn tdesktop_sponsored_report_option(
    size: usize,
    first: u8,
    second: u8,
) -> ReportOption {
    match (size, first, second) {
        (2, b'-', b'1') => ReportOption::Erase,
        (1, b'1', _) => ReportOption::Silence,
        _ => ReportOption::Send,
    }
}
