/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
use std::collections::HashSet;
use std::slice;

// Bridge buffers are borrowed for the call. Empty C++ vectors may have null data.
unsafe fn input<'a, T>(data: *const T, count: usize) -> &'a [T] {
    if count == 0 {
        &[]
    } else {
        unsafe { slice::from_raw_parts(data, count) }
    }
}

#[repr(C)]
pub struct Candidate {
    id: u64,
    inaccessible: bool,
    public_channel: bool,
}

#[repr(C)]
pub struct Row {
    index: usize,
    inaccessible: bool,
    previewable: bool,
    checkable: bool,
    selected: bool,
    already_joined: bool,
}

#[no_mangle]
pub unsafe extern "C" fn td_shared_folder_rows(
    candidates: *const Candidate,
    primary: usize,
    total: usize,
    removing: bool,
    output: *mut Row,
) -> usize {
    let candidates = unsafe { input(candidates, total) };
    let (chats, additional) = candidates.split_at(primary);
    let ordered = chats
        .iter()
        .enumerate()
        .filter(|(_, peer)| !peer.inaccessible)
        .chain(
            additional
                .iter()
                .enumerate()
                .map(|(i, peer)| (primary + i, peer)),
        )
        .chain(
            chats
                .iter()
                .enumerate()
                .filter(|(_, peer)| peer.inaccessible),
        );
    let mut seen = HashSet::new();
    let mut count = 0;
    for (index, peer) in ordered {
        if !seen.insert(peer.id) {
            continue;
        }
        let additional = index >= primary;
        let checkable = !peer.inaccessible && (!additional || removing);
        let row = Row {
            index,
            inaccessible: !additional && peer.inaccessible,
            previewable: peer.public_channel && checkable,
            checkable,
            selected: !additional && checkable,
            already_joined: additional && !removing && !peer.inaccessible,
        };
        // Output has room for every candidate, including duplicates.
        unsafe { output.add(count).write(row) };
        count += 1;
    }
    count
}

#[no_mangle]
pub unsafe extern "C" fn td_shared_folder_count(
    ids: *const u64,
    primary: usize,
    total: usize,
    removing: bool,
) -> usize {
    let (chats, additional) = unsafe { input(ids, total) }.split_at(primary);
    if chats.is_empty() {
        return additional.len();
    }
    if !removing || additional.is_empty() {
        return chats.len();
    }
    // Keep duplicates outside the primary list in the subtitle count.
    let primary_ids: HashSet<_> = chats.iter().copied().collect();
    chats.len()
        + additional
            .iter()
            .filter(|id| !primary_ids.contains(*id))
            .count()
}

#[no_mangle]
pub unsafe extern "C" fn td_shared_folder_select_all(
    id: u64,
    additional: *const u64,
    count: usize,
    removing: bool,
) -> bool {
    // Bulk selection intentionally uses membership in the additional list.
    removing || !unsafe { input(additional, count) }.contains(&id)
}

#[no_mangle]
pub extern "C" fn td_shared_folder_click(checkable: bool, checked: bool) -> u8 {
    match (checkable, checked) {
        (false, _) => 0,
        (true, false) => 1,
        (true, true) => 2,
    }
}

#[no_mangle]
pub extern "C" fn td_shared_folder_invite_view(has_filter: bool, has_missing: bool) -> u8 {
    match (has_filter, has_missing) {
        (false, false) => 0,
        (false, true) => 1,
        (true, true) => 2,
        (true, false) => 3,
    }
}

#[no_mangle]
pub extern "C" fn td_shared_folder_invite_lookup(has_filter: bool, loaded: bool) -> u8 {
    match (has_filter, loaded) {
        (false, _) => 0,
        (true, true) => 1,
        (true, false) => 2,
    }
}

#[no_mangle]
pub extern "C" fn td_shared_folder_import_click(has_selection: bool, importing: bool) -> u8 {
    match (has_selection, importing) {
        (false, _) => 0,
        (true, false) => 1,
        (true, true) => 2,
    }
}

#[no_mangle]
pub extern "C" fn td_shared_folder_join_updates(has_slug: bool) -> bool {
    !has_slug
}

#[no_mangle]
pub extern "C" fn td_shared_folder_hide_update(has_missing: bool) -> bool {
    !has_missing
}

#[no_mangle]
pub extern "C" fn td_shared_folder_skip_removal_picker(
    has_all: bool,
    has_suggestions: bool,
) -> bool {
    !has_all && !has_suggestions
}

#[no_mangle]
pub extern "C" fn td_shared_folder_remove_request(
    has_candidates: bool,
    pending: bool,
    same_filter: bool,
) -> u8 {
    match (has_candidates, pending, same_filter) {
        (false, _, _) => 0,
        (true, true, true) => 1,
        (true, true, false) => 2,
        (true, false, _) => 3,
    }
}

#[no_mangle]
pub extern "C" fn td_shared_folder_leave_chats(has_selection: bool) -> bool {
    has_selection
}

#[no_mangle]
pub extern "C" fn td_shared_folder_bad_link(code: i32) -> bool {
    code == 400
}

#[no_mangle]
pub unsafe extern "C" fn td_shared_folder_import_error(text: *const u16, count: usize) -> u8 {
    let text = unsafe { input(text, count) };
    let equals = |ascii: &str| text.iter().copied().eq(ascii.bytes().map(u16::from));
    if equals("CHANNELS_TOO_MUCH") {
        1
    } else if equals("FILTER_INCLUDE_TOO_MUCH") {
        2
    } else if equals("CHATLISTS_TOO_MUCH") {
        3
    } else if equals("INVITE_SLUG_EXPIRED") {
        4
    } else if text
        .iter()
        .copied()
        .take("FLOOD_WAIT_".len())
        .eq("FLOOD_WAIT_".bytes().map(u16::from))
    {
        5
    } else {
        0
    }
}
