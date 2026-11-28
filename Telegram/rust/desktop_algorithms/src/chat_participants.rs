/* Telegram Desktop Rust migration, GPL-3.0-or-later. api/api_chat_participants.cpp,
 * pinned f799b4f. Notices: https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL */

use std::collections::{BTreeMap, HashSet};

const CREATOR: u8 = 0;
const ADMIN: u8 = 1;
const RESTRICTED: u8 = 3;
const BANNED: u8 = 5;

#[repr(C)]
pub struct Role {
    kind: u8,
    editable: u8,
}

#[repr(C)]
pub struct Row {
    peer_id: u64,
    user_id: u64,
    kind: u8,
    is_user: u8,
    has_rank: u8,
    has_admin_rights: u8,
    has_restrictions: u8,
}

#[repr(C)]
#[derive(Default)]
pub struct Recent {
    creator: u8,
    append: u8,
    cache_admin: u8,
    cache_restricted: u8,
    store_rank: u8,
}

#[no_mangle]
pub extern "C" fn tdesktop_chat_participants_role(
    kind: u8,
    can_edit: bool,
    blocks_view: bool,
) -> Role {
    Role {
        kind: if kind == BANNED && !blocks_view {
            RESTRICTED
        } else {
            kind
        },
        editable: u8::from(matches!(kind, CREATOR | ADMIN) && can_edit),
    }
}

#[no_mangle]
pub extern "C" fn tdesktop_chat_participants_date(kind: u8, requested: u8, date: i32) -> i32 {
    if kind == requested || (requested == RESTRICTED && kind == BANNED) {
        date
    } else {
        0
    }
}

#[no_mangle]
pub extern "C" fn tdesktop_chat_participants_creator(
    kind: u8,
    is_user: bool,
    has_rank: bool,
) -> u8 {
    if kind != CREATOR || !is_user {
        0
    } else if has_rank {
        2 // Set rank.
    } else {
        1 // Remove rank.
    }
}

#[no_mangle]
pub extern "C" fn tdesktop_chat_participants_refresh(kind: u8, is_user: bool) -> u8 {
    if !is_user {
        0
    } else if matches!(kind, CREATOR | ADMIN) {
        2 // Add, preserving response order and repeated users.
    } else {
        1 // Remove.
    }
}

#[no_mangle]
pub extern "C" fn tdesktop_chat_participants_apply_recent(cached: usize, received: usize) -> bool {
    cached <= received
}

fn recent_plan(rows: &[Row]) -> impl Iterator<Item = Recent> + '_ {
    let mut seen = HashSet::new();
    rows.iter().map(move |row| {
        let append = row.is_user != 0 && seen.insert(row.peer_id);
        Recent {
            creator: u8::from(row.kind == CREATOR),
            append: u8::from(append),
            cache_admin: u8::from(append && row.has_admin_rights != 0),
            cache_restricted: u8::from(
                append && row.has_admin_rights == 0 && row.has_restrictions != 0,
            ),
            store_rank: u8::from(append && row.has_rank != 0),
        }
    })
}

/// The caller provides one output slot per row. Empty arrays may be null.
#[no_mangle]
pub unsafe extern "C" fn tdesktop_chat_participants_recent(
    rows: *const Row,
    count: usize,
    output: *mut Recent,
) {
    if count == 0 {
        return;
    }
    let rows = unsafe { std::slice::from_raw_parts(rows, count) };
    for (index, step) in recent_plan(rows).enumerate() {
        unsafe { output.add(index).write(step) };
    }
}

#[no_mangle]
pub extern "C" fn tdesktop_chat_participants_recent_bot(is_bot: bool, no_bots: bool) -> u8 {
    u8::from(is_bot) | (u8::from(is_bot && no_bots) << 1)
}

#[no_mangle]
pub extern "C" fn tdesktop_chat_participants_bot(
    state: u8,
    is_bot: bool,
    needs_info: bool,
    keyboard_matches: bool,
) -> u8 {
    (state & 0b111)
        | u8::from(is_bot)
        | (u8::from(is_bot) << 3)
        | (u8::from(is_bot && needs_info) << 1)
        | (u8::from(keyboard_matches) << 2)
}

#[repr(C)]
pub struct Admin {
    user_id: u64,
    // One-based source of the first nonempty rank, or zero for no rank.
    rank_source: usize,
}

fn admin_plan(rows: &[Row]) -> (usize, BTreeMap<u64, usize>) {
    let mut creator = 0;
    let mut adding = BTreeMap::new();
    for (index, row) in rows.iter().enumerate() {
        let source = index + 1;
        if creator == 0 && row.kind == CREATOR {
            creator = source;
        }
        if row.is_user != 0 {
            let rank = adding.entry(row.user_id).or_insert(0);
            if *rank == 0 && row.has_rank != 0 {
                *rank = source;
            }
        }
    }
    (creator, adding)
}

#[repr(C)]
pub struct AdminPlan {
    count: usize,
    creator_source: usize,
    empty: u8,
}

/// The caller provides max(count, 1) addition slots and old_count removal flags.
/// Empty input arrays and an empty removal array may be null.
#[no_mangle]
pub unsafe extern "C" fn tdesktop_chat_participants_admins(
    rows: *const Row,
    count: usize,
    old: *const u64,
    old_count: usize,
    additions: *mut Admin,
    removals: *mut u8,
) -> AdminPlan {
    let rows = if count == 0 {
        &[]
    } else {
        unsafe { std::slice::from_raw_parts(rows, count) }
    };
    let (creator_source, mut adding) = admin_plan(rows);
    let empty = adding.is_empty() && old_count == 0;
    if empty {
        adding.insert(0, 0);
    }
    if old_count != 0 {
        let old = unsafe { std::slice::from_raw_parts(old, old_count) };
        for (index, id) in old.iter().enumerate() {
            unsafe {
                removals
                    .add(index)
                    .write(u8::from(!adding.contains_key(id)))
            };
        }
    }
    let count = adding.len();
    for (index, (user_id, rank_source)) in adding.into_iter().enumerate() {
        unsafe {
            additions.add(index).write(Admin {
                user_id,
                rank_source,
            })
        };
    }
    AdminPlan {
        count,
        creator_source,
        empty: u8::from(empty),
    }
}
