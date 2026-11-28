use std::{collections::HashSet, ffi::c_void, slice};

const PRESERVE_INFO: i32 = 0;
const NO_SENDER_NAMES: i32 = 1;
const NO_NAMES_AND_CAPTIONS: i32 = 2;

#[repr(C)]
pub struct AuthorKey {
    peer: *const c_void,
    hidden: *const u16,
    hidden_size: usize,
}

#[repr(i32)]
pub enum SenderLabel {
    Removed,
    Full,
    Two,
    Many,
}

#[repr(i32)]
#[derive(Clone, Copy)]
pub enum ItemRule {
    Forced,
    Dropped,
    DropSetting,
    RichPage,
}

#[repr(i32)]
pub enum AuthorRule {
    EditorAllowed,
    Premium,
    Forced,
    RichPage,
    DropSetting,
}

type ReadVersion = extern "C-unwind" fn(*const c_void, usize) -> i32;
type ReadAuthor = extern "C-unwind" fn(*mut c_void, usize, *mut AuthorKey);
type AppendAuthor = extern "C-unwind" fn(*mut c_void);
type ReadDropped = extern "C-unwind" fn(*const c_void) -> bool;
type ReadItemRule = extern "C-unwind" fn(*const c_void, usize, ItemRule) -> bool;
type ReadAuthorRule = extern "C-unwind" fn(*const c_void, AuthorRule) -> bool;

#[no_mangle]
pub extern "C-unwind" fn td_forward_panel_name_version(
    options: i32,
    count: usize,
    items: *const c_void,
    read: ReadVersion,
) -> i32 {
    match options {
        PRESERVE_INFO => (0..count).fold(0i32, |sum, index| sum.wrapping_add(read(items, index))),
        NO_NAMES_AND_CAPTIONS => -3,
        _ => -2,
    }
}

/// The read callback supplies a live peer identity or a UTF-16 view valid
/// until the append callback runs. Only the copied hidden name is retained.
#[no_mangle]
pub unsafe extern "C-unwind" fn td_forward_panel_collect_authors(
    count: usize,
    context: *mut c_void,
    read: ReadAuthor,
    append: AppendAuthor,
) {
    let mut peers = HashSet::new();
    let mut hidden_names = HashSet::<Vec<u16>>::new();
    for index in 0..count {
        let mut key = AuthorKey {
            peer: std::ptr::null(),
            hidden: std::ptr::null(),
            hidden_size: 0,
        };
        read(context, index, &mut key);
        let inserted = if !key.peer.is_null() {
            peers.insert(key.peer)
        } else {
            let name = if key.hidden_size == 0 {
                &[]
            } else {
                unsafe { slice::from_raw_parts(key.hidden, key.hidden_size) }
            };
            if hidden_names.contains(name) {
                false
            } else {
                hidden_names.insert(name.to_vec())
            }
        };
        if inserted {
            append(context);
        }
    }
}

#[no_mangle]
pub extern "C-unwind" fn td_forward_panel_sender_label(
    options: i32,
    authors: usize,
    items: *const c_void,
    dropped: ReadDropped,
) -> SenderLabel {
    if options != PRESERVE_INFO || dropped(items) {
        SenderLabel::Removed
    } else {
        match authors {
            0 | 1 => SenderLabel::Full,
            2 => SenderLabel::Two,
            _ => SenderLabel::Many,
        }
    }
}

#[no_mangle]
pub extern "C" fn td_forward_panel_keep_captions(options: i32) -> bool {
    options != NO_NAMES_AND_CAPTIONS
}

#[no_mangle]
pub extern "C" fn td_forward_panel_single_preview(count: i32) -> bool {
    count < 2
}

#[no_mangle]
pub extern "C" fn td_forward_panel_filter_emoji(options: i32, drop_forwarded_info: bool) -> bool {
    drop_forwarded_info || options != PRESERVE_INFO
}

#[no_mangle]
pub extern "C" fn td_forward_panel_normalize_option(options: i32, can_hide: bool) -> i32 {
    if can_hide {
        options
    } else {
        PRESERVE_INFO
    }
}

#[no_mangle]
pub extern "C" fn td_forward_panel_next_option(options: i32, captions: i32) -> i32 {
    match options {
        PRESERVE_INFO => NO_SENDER_NAMES,
        NO_SENDER_NAMES if captions != 0 => NO_NAMES_AND_CAPTIONS,
        _ => PRESERVE_INFO,
    }
}

#[no_mangle]
pub extern "C-unwind" fn td_forward_panel_item_rule(
    count: usize,
    items: *const c_void,
    rule: ItemRule,
    read: ReadItemRule,
) -> bool {
    match rule {
        ItemRule::Forced | ItemRule::Dropped => (0..count).all(|index| read(items, index, rule)),
        ItemRule::DropSetting | ItemRule::RichPage => {
            (0..count).any(|index| read(items, index, rule))
        }
    }
}

#[no_mangle]
pub extern "C-unwind" fn td_forward_panel_can_hide(
    count: usize,
    context: *const c_void,
    read: ReadAuthorRule,
) -> bool {
    use AuthorRule::*;
    if count == 0 {
        return true;
    }
    if read(context, Forced) || (!read(context, EditorAllowed) && read(context, RichPage)) {
        return false;
    }
    read(context, Premium) || !read(context, RichPage)
}

#[no_mangle]
pub extern "C-unwind" fn td_forward_panel_premium_required(
    count: usize,
    context: *const c_void,
    read: ReadAuthorRule,
) -> bool {
    use AuthorRule::*;
    read(context, EditorAllowed)
        && count != 0
        && !read(context, Premium)
        && !read(context, Forced)
        && read(context, RichPage)
        && read(context, DropSetting)
}
