/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
use std::slice;

#[repr(C)]
pub struct HistoryItem {
    number: i32,
    normal: bool,
    undone: bool,
    undoable: bool,
}

#[no_mangle]
pub unsafe extern "C" fn tdesktop_editor_history_target(
    items: *const HistoryItem,
    count: usize,
    redo: bool,
) -> usize {
    if count == 0 {
        return count;
    }
    let items = unsafe { slice::from_raw_parts(items, count) };
    let target = if redo {
        items
            .iter()
            .enumerate()
            .filter(|(_, item)| item.undone)
            .min_by_key(|(_, item)| item.number)
    } else {
        items
            .iter()
            .enumerate()
            .filter(|(_, item)| item.normal && item.undoable)
            .max_by_key(|(_, item)| item.number)
    };
    target.map_or(count, |(index, _)| index)
}
