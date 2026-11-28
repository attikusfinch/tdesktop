/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
use std::slice;

const SAME_BOT: u8 = 0x01;
const BOT: u8 = 0x02;
const USER: u8 = 0x04;
const GROUP: u8 = 0x08;
const BROADCAST: u8 = 0x10;
const IN_ATTACH_MENU: u8 = 0x20;
const SAME_BOT_RECIPIENT: u8 = 0x40;

const OPEN_BOT: u8 = 0x01;
const REMOVE_FROM_MENU: u8 = 0x02;
const REMOVE_FROM_MAIN_MENU: u8 = 0x04;
const REPORT: u8 = 0x10;
const CLIPBOARD_READ: u8 = 0x20;

#[repr(C)]
pub struct PeerTypeText {
    data: *const u16,
    size: usize,
}

impl PeerTypeText {
    unsafe fn units(&self) -> &[u16] {
        if self.size == 0 {
            &[]
        } else {
            unsafe { slice::from_raw_parts(self.data, self.size) }
        }
    }
}

fn peer_type(name: &[u16]) -> u8 {
    let matches = |ascii: &[u8]| {
        name.len() == ascii.len()
            && name
                .iter()
                .copied()
                .eq(ascii.iter().copied().map(u16::from))
    };
    if matches(b"users") {
        USER
    } else if matches(b"bots") {
        BOT
    } else if matches(b"groups") {
        GROUP
    } else if matches(b"channels") {
        BROADCAST
    } else {
        0
    }
}

#[no_mangle]
pub unsafe extern "C" fn td_inline_bot_peer_types_from_names(
    names: *const PeerTypeText,
    count: usize,
) -> u8 {
    if count == 0 {
        return 0;
    }
    let names = unsafe { slice::from_raw_parts(names, count) };
    names
        .iter()
        .fold(0, |types, name| types | peer_type(unsafe { name.units() }))
}

#[no_mangle]
pub unsafe extern "C" fn td_inline_bot_parse_choose_types(choose: PeerTypeText) -> u8 {
    unsafe { choose.units() }
        .split(|&ch| ch == u16::from(b' '))
        .fold(0, |types, name| types | peer_type(name))
}

#[no_mangle]
pub unsafe extern "C" fn td_inline_bot_filter_attach_menu(
    recipient: u8,
    candidates: *mut u8,
    count: usize,
) {
    if count == 0 {
        return;
    }
    for candidate in unsafe { slice::from_raw_parts_mut(candidates, count) } {
        let kind = if *candidate & SAME_BOT_RECIPIENT != 0 {
            SAME_BOT
        } else {
            recipient
        };
        *candidate = u8::from(*candidate & IN_ATTACH_MENU != 0 && *candidate & kind != 0);
    }
}

#[repr(u8)]
pub enum PanelSource {
    Other,
    MainMenu,
    AttachMenu,
    LinkAttachMenu,
}

#[no_mangle]
pub extern "C" fn td_inline_bot_panel_policy(
    source: PanelSource,
    context_is_other_peer: bool,
    attached: bool,
    inactive: bool,
    in_main_menu: bool,
    in_attach_menu: bool,
    can_report: bool,
) -> u8 {
    let direct_menu = matches!(source, PanelSource::MainMenu | PanelSource::AttachMenu);
    let mut policy = 0;
    if matches!(source, PanelSource::MainMenu) || context_is_other_peer {
        policy |= OPEN_BOT;
    }
    if attached
        && (!inactive || in_main_menu)
        && (direct_menu || matches!(source, PanelSource::LinkAttachMenu))
    {
        policy |= if in_main_menu {
            REMOVE_FROM_MAIN_MENU
        } else {
            REMOVE_FROM_MENU
        };
    }
    if can_report {
        policy |= REPORT;
    }
    if direct_menu || (attached && (in_attach_menu || in_main_menu)) {
        policy |= CLIPBOARD_READ;
    }
    policy
}
