/* Telegram Desktop Rust migration, GPL-3.0-or-later. api/api_user_privacy.cpp,
 * pinned f799b4f. Notices: https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL */

use std::ffi::c_void;

#[repr(u8)]
#[derive(Clone, Copy, PartialEq, Eq)]
pub enum Kind {
    AllowAll,
    AllowContacts,
    AllowCloseFriends,
    DisallowAll,
    DisallowContacts,
    AllowPremium,
    AllowBots,
    DisallowBots,
    AllowUsers,
    AllowChats,
    DisallowUsers,
    DisallowChats,
}

#[repr(C)]
pub struct Summary {
    option: Kind,
    allow_premium: bool,
    allow_bots: bool,
    disallow_bots: bool,
}

type Read = unsafe extern "C" fn(*mut c_void, usize, *mut usize) -> Kind;
type Resolve = unsafe extern "C" fn(*mut c_void, Kind, usize) -> usize;
type Append = unsafe extern "C" fn(*mut c_void, Kind, usize);
type Collect = unsafe extern "C" fn(*mut c_void, Kind, usize) -> bool;
type Emit = unsafe extern "C" fn(*mut c_void, Kind);

/// # Safety
/// The context and all callbacks must obey the private synchronous ABI.
/// Read must return a valid Kind and Resolve must return stable peer identities.
#[no_mangle]
pub unsafe extern "C" fn tdesktop_user_privacy_read(
    count: usize,
    context: *mut c_void,
    read: Read,
    resolve: Resolve,
    append: Append,
) -> Summary {
    use Kind::*;

    let mut option = None;
    let mut summary = Summary {
        option: DisallowAll,
        allow_premium: false,
        allow_bots: false,
        disallow_bots: false,
    };
    let mut seen = std::collections::HashSet::new();
    for index in 0..count {
        let mut length = 0;
        // SAFETY: The callback borrows length only for this call.
        let kind = unsafe { read(context, index, &mut length) };
        match kind {
            AllowAll | AllowContacts | AllowCloseFriends | DisallowAll => {
                option.get_or_insert(kind);
            }
            DisallowContacts => {}
            AllowPremium => summary.allow_premium = true,
            AllowBots => summary.allow_bots = true,
            DisallowBots => summary.disallow_bots = true,
            AllowUsers | AllowChats | DisallowUsers | DisallowChats => {
                for peer_index in 0..length {
                    // SAFETY: Resolve reads an entry of the current rule.
                    let peer = unsafe { resolve(context, kind, peer_index) };
                    if peer != 0 && seen.insert(peer) {
                        // SAFETY: Append receives the live identity just resolved.
                        unsafe { append(context, kind, peer) };
                    }
                }
            }
        }
    }
    summary.option = option.unwrap_or(DisallowAll);
    summary
}

/// # Safety
/// The context and all callbacks must obey the private synchronous ABI.
/// Summary must carry one of the four base options.
#[no_mangle]
pub unsafe extern "C" fn tdesktop_user_privacy_build(
    summary: Summary,
    ignore_always: bool,
    ignore_never: bool,
    always_count: usize,
    never_count: usize,
    context: *mut c_void,
    collect: Collect,
    emit: Emit,
) {
    use Kind::*;

    let collect_lists = |users, chats, count| {
        let mut has_users = false;
        let mut has_chats = false;
        // SAFETY: Each pass visits the selected exception list in index order.
        for index in 0..count {
            has_users |= unsafe { collect(context, users, index) };
        }
        for index in 0..count {
            has_chats |= unsafe { collect(context, chats, index) };
        }
        if has_users {
            unsafe { emit(context, users) };
        }
        if has_chats {
            unsafe { emit(context, chats) };
        }
    };

    // SAFETY: Emit synchronously consumes the specified rule in the native context.
    unsafe {
        if !ignore_always {
            collect_lists(AllowUsers, AllowChats, always_count);
            if summary.option != AllowAll && summary.allow_premium {
                emit(context, AllowPremium);
            }
            if summary.option != AllowAll && summary.allow_bots {
                emit(context, AllowBots);
            }
        }
        if !ignore_never {
            collect_lists(DisallowUsers, DisallowChats, never_count);
            if summary.option != DisallowAll && summary.disallow_bots {
                emit(context, DisallowBots);
            }
        }
        emit(context, summary.option);
    }
}
