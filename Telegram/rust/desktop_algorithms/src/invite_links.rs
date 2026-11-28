use std::ffi::c_void;

#[repr(u8)]
pub enum PermanentOp {
    Prepend,
    Set,
    Clear,
}

#[repr(u8)]
pub enum PermanentAction {
    Ignore,
    Usage,
    Insert,
    Remove,
}

#[repr(C)]
pub struct PermanentPlan {
    count: i32,
    action: PermanentAction,
    retire: bool,
    after_first: bool,
}

#[repr(u8)]
pub enum JoinAction {
    Ignore,
    Prepend,
    Invalidate,
}

type Read = unsafe extern "C" fn(*const c_void, usize) -> u8;
type Apply = unsafe extern "C" fn(*mut c_void, usize, bool);

fn after_removal(count: i32) -> i32 {
    count - i32::from(count > 0)
}

#[no_mangle]
pub extern "C" fn tdesktop_invite_links_active(permanent: bool, revoked: bool) -> bool {
    permanent && !revoked
}

#[no_mangle]
pub extern "C" fn tdesktop_invite_links_permanent(
    operation: PermanentOp,
    had_permanent: bool,
    incoming_permanent: bool,
    same_link: bool,
    usage_changed: bool,
    count: i32,
) -> PermanentPlan {
    use PermanentAction::*;
    let (action, retire, after_first, increment) = match operation {
        PermanentOp::Prepend => (
            Insert,
            had_permanent && incoming_permanent,
            had_permanent && !incoming_permanent,
            1,
        ),
        PermanentOp::Set if had_permanent && same_link => {
            (if usage_changed { Usage } else { Ignore }, false, false, 0)
        }
        PermanentOp::Set => (Insert, had_permanent, false, 0),
        PermanentOp::Clear if had_permanent => (Remove, true, false, 0),
        PermanentOp::Clear => (Ignore, false, false, 0),
    };
    let count = if retire { after_removal(count) } else { count };
    PermanentPlan {
        count: count.wrapping_add(increment),
        action,
        retire,
        after_first,
    }
}

#[no_mangle]
pub unsafe extern "C" fn tdesktop_invite_links_page(
    size: usize,
    keep_permanent: bool,
    context: *const c_void,
    active: Read,
    order: *mut usize,
) -> usize {
    let first = if keep_permanent {
        None
    } else {
        (0..size).find(|&i| unsafe { active(context, i) != 0 })
    };
    let mut written = 0;
    for i in first.into_iter().chain((0..size).filter(|&i| {
        if keep_permanent {
            unsafe { active(context, i) == 0 }
        } else {
            Some(i) != first
        }
    })) {
        unsafe { order.add(written).write(i) };
        written += 1;
    }
    written
}

#[no_mangle]
pub extern "C" fn tdesktop_invite_links_page_count(
    server_count: i32,
    actual_count: i32,
    kept_permanent: bool,
) -> i32 {
    if kept_permanent {
        server_count.max(actual_count)
    } else {
        server_count
    }
}

#[no_mangle]
pub unsafe extern "C" fn tdesktop_invite_links_update(
    size: usize,
    count: i32,
    external: bool,
    revoked: bool,
    context: *mut c_void,
    read: Read,
    apply: Apply,
) -> i32 {
    for i in 0..size {
        let flags = unsafe { read(context, i) };
        if flags & 1 == 0 {
            continue;
        }
        let erase = !external && revoked && flags & 2 == 0;
        unsafe { apply(context, i, erase) };
        if !external {
            return if erase { after_removal(count) } else { count };
        }
    }
    count
}

#[no_mangle]
pub extern "C" fn tdesktop_invite_links_join_action(
    approved: bool,
    empty_link: bool,
) -> JoinAction {
    match (approved, empty_link) {
        (false, _) => JoinAction::Ignore,
        (true, false) => JoinAction::Prepend,
        (true, true) => JoinAction::Invalidate,
    }
}

#[no_mangle]
pub extern "C" fn tdesktop_invite_links_join_preview(
    cached_count: i32,
    loaded: i32,
    full_count: i32,
) -> i32 {
    if cached_count == full_count && (full_count == 0 || loaded != 0) {
        -1
    } else {
        loaded.min(full_count.max(0))
    }
}
