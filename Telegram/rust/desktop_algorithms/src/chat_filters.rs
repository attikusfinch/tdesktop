/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
use std::collections::HashSet;
use std::ffi::c_void;

const CONTACTS: u16 = 1 << 0;
const NON_CONTACTS: u16 = 1 << 1;
const GROUPS: u16 = 1 << 2;
const CHANNELS: u16 = 1 << 3;
const BOTS: u16 = 1 << 4;
const NO_MUTED: u16 = 1 << 5;
const NO_READ: u16 = 1 << 6;
const NO_ARCHIVED: u16 = 1 << 7;
const RULES_MASK: u16 = (1 << 8) - 1;
const CHATLIST: u16 = 1 << 8;
const HAS_MY_LINKS: u16 = 1 << 9;
const STATIC_TITLE: u16 = 1 << 10;

const NEVER: u32 = 0;
const COMMUNITY: u32 = 1;
const BADGES: u32 = 2;
const MUTED: u32 = 3;
const FOLDER_KNOWN: u32 = 4;
const ARCHIVED: u32 = 5;
const FAKE_UNREAD: u32 = 6;
const ALWAYS: u32 = 7;

#[no_mangle]
pub extern "C" fn td_chat_filter_static_title(flags: u16, enabled: u8) -> u16 {
    (flags & !STATIC_TITLE) | if enabled != 0 { STATIC_TITLE } else { 0 }
}

#[no_mangle]
pub extern "C" fn td_chat_filter_chatlist(flags: u16, enabled: u8, links: u8) -> u16 {
    let rules = flags & RULES_MASK;
    if enabled == 0 {
        rules
    } else {
        rules | CHATLIST | if links != 0 { HAS_MY_LINKS } else { 0 }
    }
}

#[no_mangle]
pub extern "C" fn td_chat_filter_user_type(bot: u8, contact: u8) -> u16 {
    if bot != 0 {
        BOTS
    } else if contact != 0 {
        CONTACTS
    } else {
        NON_CONTACTS
    }
}

#[no_mangle]
pub extern "C" fn td_chat_filter_chat_type(broadcast: u8) -> u16 {
    if broadcast != 0 {
        CHANNELS
    } else {
        GROUPS
    }
}

#[no_mangle]
pub extern "C" fn td_chat_filter_contains(
    flags: u16,
    chat_type: u16,
    ignore_fake_unread: u8,
    context: *mut c_void,
    query: unsafe extern "C" fn(*mut c_void, u32) -> u8,
) -> u8 {
    // The callback borrows the native context only for this call. Read history
    // properties in their original order, including badges before the type gate.
    let read = |property| unsafe { query(context, property) };
    let has = |property| read(property) != 0;
    if has(NEVER) {
        return 0;
    }
    if has(COMMUNITY) {
        return has(ALWAYS).into();
    }
    let badges = if flags & (NO_MUTED | NO_READ) != 0 {
        read(BADGES)
    } else {
        0
    };
    let unread = badges & 1 != 0;
    let mention = badges & 2 != 0;
    let in_main = || has(FOLDER_KNOWN) && !has(ARCHIVED);
    let matches = flags & chat_type != 0
        && (flags & NO_MUTED == 0 || !has(MUTED) || (mention && in_main()))
        && (flags & NO_READ == 0
            || unread
            || mention
            || (ignore_fake_unread == 0 && has(FAKE_UNREAD)))
        && (flags & NO_ARCHIVED == 0 || in_main());
    (matches || has(ALWAYS)).into()
}

#[no_mangle]
pub extern "C" fn td_chat_filter_can_remove(flags: u16, always_count: usize) -> u8 {
    (always_count > 1 || flags & !(NO_MUTED | NO_READ | NO_ARCHIVED) != 0).into()
}

#[no_mangle]
pub extern "C" fn td_chat_filter_rule_flags_changed(before: u16, after: u16) -> u8 {
    ((before ^ after) & RULES_MASK != 0).into()
}

#[no_mangle]
pub extern "C" fn td_chat_filter_chatlist_flags_changed(before: u16, after: u16) -> u8 {
    ((before ^ after) & (CHATLIST | HAS_MY_LINKS) != 0).into()
}

#[no_mangle]
pub extern "C" fn td_chat_filter_notify_received(changed: u8, loaded: u8, reloading: u8) -> u8 {
    (changed != 0 || loaded == 0 || reloading != 0).into()
}

#[no_mangle]
pub extern "C" fn td_chat_filter_needs_archive(flags: u16) -> u8 {
    (flags & NO_ARCHIVED == 0).into()
}

// Array pointers are borrowed for the call. Empty arrays may have null data.
unsafe fn input<'a, T>(data: *const T, len: usize) -> &'a [T] {
    if len == 0 {
        &[]
    } else {
        unsafe { std::slice::from_raw_parts(data, len) }
    }
}

#[repr(u32)]
enum ReconcileAction {
    Insert = 0,
    Update = 1,
    SwapAndUpdate = 2,
}

#[repr(C)]
pub struct ReconcileStep {
    source: usize,
    action: ReconcileAction,
}

#[no_mangle]
pub unsafe extern "C" fn td_chat_filter_find(ids: *const i32, len: usize, id: i32) -> usize {
    unsafe { input(ids, len) }
        .iter()
        .position(|&value| value == id)
        .unwrap_or(len)
}

#[no_mangle]
pub unsafe extern "C" fn td_chat_filter_reconcile(
    ids: *const i32,
    len: usize,
    position: usize,
    id: i32,
) -> ReconcileStep {
    let ids = unsafe { input(ids, len) };
    let source = ids[position..]
        .iter()
        .position(|&value| value == id)
        .map_or(len, |offset| position + offset);
    let action = if source == len {
        ReconcileAction::Insert
    } else if source == position {
        ReconcileAction::Update
    } else {
        ReconcileAction::SwapAndUpdate
    };
    ReconcileStep { source, action }
}

#[no_mangle]
pub unsafe extern "C" fn td_chat_filter_needs_default(ids: *const i32, len: usize) -> u8 {
    (!unsafe { input(ids, len) }.contains(&0)).into()
}

#[no_mangle]
pub unsafe extern "C" fn td_chat_filter_order(
    ids: *const i32,
    len: usize,
    order: *const i32,
    order_len: usize,
    swaps: *mut usize,
) -> u8 {
    if len != order_len {
        return 0;
    }
    let mut ids = unsafe { input(ids, len) }.to_vec();
    let order = unsafe { input(order, order_len) };
    for (position, id) in order.iter().enumerate() {
        let Some(offset) = ids[position..].iter().position(|value| value == id) else {
            return 0;
        };
        let source = position + offset;
        ids.swap(position, source);
        unsafe { swaps.add(position).write(source) };
    }
    1
}

#[no_mangle]
pub unsafe extern "C" fn td_chat_filter_lookup_id(
    ids: *const i32,
    len: usize,
    index: usize,
    premium: u8,
) -> i32 {
    let ids = unsafe { input(ids, len) };
    if premium != 0 || ids[0] == 0 {
        return ids[index];
    }
    if index == 0 {
        return 0;
    }
    let default = ids.iter().position(|&id| id == 0).unwrap_or(len);
    ids[if index <= default { index - 1 } else { index }]
}

#[no_mangle]
pub unsafe extern "C" fn td_chat_filter_pinned(
    always: *const usize,
    always_len: usize,
    candidates: *const usize,
    candidates_len: usize,
    limit: usize,
    accepted: *mut u8,
) {
    let mut always: HashSet<_> = unsafe { input(always, always_len) }
        .iter()
        .copied()
        .collect();
    for (index, &candidate) in unsafe { input(candidates, candidates_len) }
        .iter()
        .enumerate()
    {
        let decision = if always.contains(&candidate) {
            1
        } else if always.len() < limit {
            always.insert(candidate);
            2 // New exception, to be inserted into the native set.
        } else {
            0
        };
        unsafe { accepted.add(index).write(decision) };
    }
}
