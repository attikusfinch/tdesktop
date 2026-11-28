// This file is part of Telegram Desktop.
// For license and copyright information please see ../../../LEGAL.

use std::ffi::c_void;

const SERVER_MAX: i64 = 1 << 56;
const EDIT_SHIFT: i64 = SERVER_MAX;
const CLOUD_SHIFT: i64 = 2 * SERVER_MAX;
const SHORTCUT_SHIFT: i64 = 3 * SERVER_MAX;
const MONOFORUM_BIT: i64 = 1 << 60;
const MONOFORUM_MASK: i64 = MONOFORUM_BIT - 1;
const OLD_EDIT_SHIFT: i64 = 0x3fff_ffff;

fn thread_key(topic: i64, peer: u64, user: bool, shift: i64) -> i64 {
    if !(0..SERVER_MAX).contains(&topic) || !user || peer >= SERVER_MAX as u64 {
        return 0;
    }
    match (topic, peer, shift) {
        (0, 0, CLOUD_SHIFT) => -2,
        (0, 0, _) => shift - 1,
        (0, peer, _) => shift + MONOFORUM_BIT + peer as i64,
        (topic, _, _) => shift + topic,
    }
}

fn in_shift(value: i64, shift: i64) -> bool {
    value > shift && value < shift + SERVER_MAX
}

fn decode_thread(value: i64) -> i64 {
    [CLOUD_SHIFT, EDIT_SHIFT, 0]
        .into_iter()
        .find(|&shift| in_shift(value, shift))
        .map_or(0, |shift| value - shift)
}

#[no_mangle]
pub extern "C" fn td_draft_key(operation: u8, value: i64, peer: u64, user: u8) -> i64 {
    match operation {
        0 => thread_key(value, peer, user != 0, 0),
        1 => thread_key(value, peer, user != 0, EDIT_SHIFT),
        2 => thread_key(value, peer, user != 0, CLOUD_SHIFT),
        3 => -3,
        4 => EDIT_SHIFT - 3,
        5 => -4,
        6 => EDIT_SHIFT - 4,
        7 | 8 if (0..SERVER_MAX).contains(&value) => {
            SHORTCUT_SHIFT + value + if operation == 8 { EDIT_SHIFT } else { 0 }
        }
        9 => match value {
            x if x == OLD_EDIT_SHIFT - 1 => EDIT_SHIFT - 1,
            x if x == OLD_EDIT_SHIFT - 3 => EDIT_SHIFT - 3,
            x if (1..0x4000_0000).contains(&x) => x,
            x if x > OLD_EDIT_SHIFT && x < OLD_EDIT_SHIFT + 0x0400_0000 => {
                EDIT_SHIFT + x - OLD_EDIT_SHIFT
            }
            _ => 0,
        },
        10 => i64::from(value == -1 || (value > 0 && (value & MONOFORUM_MASK) < SERVER_MAX)),
        11 => i64::from(value == -2 || in_shift(value & MONOFORUM_MASK, CLOUD_SHIFT)),
        12 if value & MONOFORUM_BIT == 0 => decode_thread(value),
        13 if value & MONOFORUM_BIT != 0 => decode_thread(value & MONOFORUM_MASK),
        _ => 0,
    }
}

type CheckEmpty = extern "C-unwind" fn(*const c_void) -> u8;
type CompareField = extern "C-unwind" fn(*const c_void, *const c_void, u8) -> u8;

#[no_mangle]
pub extern "C-unwind" fn td_draft_is_null(
    draft: *const c_void,
    rich: u8,
    reply: u8,
    suggest: u8,
    empty: CheckEmpty,
) -> u8 {
    u8::from(draft.is_null() || (rich == 0 && reply == 0 && suggest == 0 && empty(draft) != 0))
}

#[no_mangle]
pub extern "C-unwind" fn td_draft_equal(
    a: *const c_void,
    b: *const c_void,
    a_null: u8,
    b_null: u8,
    a_rich: u8,
    b_rich: u8,
    compare: CompareField,
) -> u8 {
    if a_null != 0 || b_null != 0 {
        return u8::from(a_null == b_null);
    }
    if a_rich != b_rich {
        return 0;
    }
    let first_field = if a_rich != 0 { 0 } else { 1 };
    u8::from((first_field..=4).all(|field| compare(a, b, field) != 0))
}

#[no_mangle]
pub extern "C" fn td_draft_preview(
    large: u8,
    small: u8,
    invert: u8,
    manual: u8,
    removed: u8,
) -> u8 {
    u8::from(large != 0)
        | (u8::from(small != 0) << 1)
        | (u8::from(invert != 0) << 2)
        | (u8::from(manual != 0) << 3)
        | (u8::from(removed != 0) << 4)
}

#[no_mangle]
pub extern "C" fn td_draft_parse_preview(rich: u8, has_media: u8) -> u8 {
    u8::from(rich == 0 && has_media != 0)
}

#[repr(u8)]
pub enum Reconcile {
    Keep = 0,
    Clear = 1,
    Clone = 2,
    Copy = 3,
    KeepAndSetDate = 4,
    ResetCloud = 5,
}

#[no_mangle]
pub extern "C" fn td_draft_local_from_cloud(
    cloud_present: u8,
    cloud_null: u8,
    cloud_rich: u8,
    cloud_date: i32,
    local_present: u8,
    local_null: u8,
    local_date: i32,
    same_draft: u8,
) -> Reconcile {
    if cloud_present == 0 {
        Reconcile::Clear
    } else if cloud_null != 0
        || cloud_rich != 0
        || cloud_date == 0
        || (local_null == 0 && local_date != 0 && cloud_date < local_date)
    {
        Reconcile::Keep
    } else {
        copy_action(local_present, same_draft)
    }
}

#[no_mangle]
pub extern "C" fn td_draft_cloud_from_local(
    source_null: u8,
    cloud_present: u8,
    same_draft: u8,
) -> Reconcile {
    if source_null != 0 {
        Reconcile::ResetCloud
    } else {
        copy_action(cloud_present, same_draft)
    }
}

fn copy_action(destination_present: u8, same_draft: u8) -> Reconcile {
    if destination_present == 0 {
        Reconcile::Clone
    } else if same_draft == 0 {
        Reconcile::Copy
    } else {
        Reconcile::KeepAndSetDate
    }
}

#[no_mangle]
pub extern "C" fn td_draft_skip_cloud(
    compose_open: u8,
    saving: u8,
    has_deadline: u8,
    date: i32,
    deadline: i32,
) -> u8 {
    u8::from(compose_open != 0 || saving != 0 || (has_deadline != 0 && date < deadline))
}

#[no_mangle]
pub extern "C" fn td_draft_accept_cloud_after(after: i32, saved_at: i32) -> i32 {
    after.max(saved_at.saturating_add(2))
}
