use std::ffi::c_void;

type IdAt = extern "C" fn(*const c_void, usize) -> i64;
type ItemAt = extern "C" fn(*const c_void, usize) -> *const c_void;
type CopyItem = extern "C" fn(*mut c_void, usize, usize);
type HasText = extern "C" fn(*const c_void, usize) -> bool;

const MAX_ITEMS_IN_GROUP: usize = 10;

fn insertion_position(items: *const c_void, size: usize, id: i64, id_at: IdAt) -> usize {
    (0..size)
        .find(|&index| id_at(items, index) > id)
        .unwrap_or(size)
}

#[no_mangle]
pub unsafe extern "C" fn tdesktop_message_groups_register(
    items: *const c_void,
    size: usize,
    id: i64,
    id_at: IdAt,
    position: *mut usize,
) -> bool {
    if size >= MAX_ITEMS_IN_GROUP {
        return false;
    }
    unsafe { position.write(insertion_position(items, size, id, id_at)) };
    true
}

#[no_mangle]
pub extern "C" fn tdesktop_message_groups_remove(
    items: *mut c_void,
    size: usize,
    item: *const c_void,
    item_at: ItemAt,
    copy_item: CopyItem,
) -> usize {
    let mut kept = 0;
    for index in 0..size {
        if item_at(items, index) != item {
            if kept != index {
                copy_item(items, kept, index);
            }
            kept += 1;
        }
    }
    kept
}

#[no_mangle]
pub unsafe extern "C" fn tdesktop_message_groups_reposition(
    items: *const c_void,
    size: usize,
    item: *const c_void,
    id: i64,
    id_at: IdAt,
    item_at: ItemAt,
    current: *mut usize,
    position: *mut usize,
) {
    let insertion = insertion_position(items, size, id, id_at);
    let existing = (0..size)
        .find(|&index| item_at(items, index) == item)
        .unwrap_or(size);
    let destination = if existing < insertion {
        insertion - 1
    } else if existing == insertion {
        // An existing item cannot be strictly greater than its own ID.
        size
    } else {
        insertion
    };
    unsafe {
        current.write(existing);
        position.write(destination);
    }
}

#[no_mangle]
pub extern "C" fn tdesktop_message_groups_edit(
    items: *const c_void,
    size: usize,
    has_text: HasText,
) -> usize {
    (0..size).find(|&index| has_text(items, index)).unwrap_or(0)
}
