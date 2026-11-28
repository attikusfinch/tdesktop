#[repr(u8)]
pub enum Primary {
    Unlock,
    Add,
    Edit,
    Done,
    Remove,
}

#[repr(u8)]
pub enum Press {
    DismissPreview,
    Ignore,
    Interact,
}

#[repr(u8)]
pub enum Release {
    DismissPreview,
    AddCell,
    Choose,
    Ignore,
}

#[no_mangle]
pub extern "C" fn tdesktop_sticker_set_box_primary(
    not_installed: bool,
    locked: bool,
    creator: bool,
    official: bool,
) -> Primary {
    if not_installed {
        if locked {
            Primary::Unlock
        } else {
            Primary::Add
        }
    } else if creator {
        Primary::Edit
    } else if official {
        Primary::Done
    } else {
        Primary::Remove
    }
}

#[no_mangle]
pub extern "C" fn tdesktop_sticker_set_box_press(preview_locked: bool, left_button: bool) -> Press {
    if preview_locked {
        Press::DismissPreview
    } else if left_button {
        Press::Interact
    } else {
        Press::Ignore
    }
}

#[no_mangle]
pub extern "C" fn tdesktop_sticker_set_box_release(
    preview_shown: bool,
    add_cell_pressed: bool,
    timer_active: bool,
) -> Release {
    if preview_shown {
        Release::DismissPreview
    } else if add_cell_pressed {
        Release::AddCell
    } else if timer_active {
        Release::Choose
    } else {
        Release::Ignore
    }
}

#[no_mangle]
pub extern "C" fn tdesktop_sticker_set_box_preview(
    has_document: bool,
    index: i32,
    shown: i32,
) -> bool {
    has_document && index != shown
}

#[no_mangle]
pub extern "C" fn tdesktop_sticker_set_box_selection(selected: i32, masks: bool) -> i32 {
    if masks {
        -1
    } else {
        selected
    }
}

#[no_mangle]
pub extern "C" fn tdesktop_sticker_set_box_shift(
    index: i32,
    dragged: i32,
    target: i32,
    shift: i32,
) -> i32 {
    if index < dragged.min(target) || index > dragged.max(target) {
        0
    } else if dragged <= index && index <= target {
        match shift {
            0 => -1,
            1 => 0,
            _ => shift,
        }
    } else if target <= index && index < dragged {
        match shift {
            0 => 1,
            -1 => 0,
            _ => shift,
        }
    } else {
        shift
    }
}

#[no_mangle]
pub extern "C" fn tdesktop_sticker_set_box_hit(row: i32, column: i32, per_row: i32) -> i32 {
    if row < 0 || column < 0 || column >= per_row {
        -1
    } else {
        row * per_row + column
    }
}

#[no_mangle]
pub extern "C" fn tdesktop_sticker_set_box_has_room(count: i32, limit: i32) -> bool {
    count < limit
}
