use crate::message_bar::tdesktop_message_bar_center as center;

#[repr(C)]
pub struct Geometry {
    left: i32,
    name_left: i32,
    check_offset: i32,
    caption_top: i32,
}

#[repr(C)]
pub struct Controls {
    show_edit: bool,
    show_delete: bool,
    move_delete: bool,
    count: i32,
}

#[repr(C)]
pub struct Widths {
    name: i32,
    caption: i32,
}

#[repr(C)]
pub struct Buttons {
    edit_right: i32,
    delete_right: i32,
}

#[repr(C)]
pub struct Interaction {
    rename_enabled: bool,
    selectable: bool,
    selection_mode: bool,
    name_pressed: bool,
    select_pressed: bool,
}

#[no_mangle]
pub extern "C" fn tdesktop_attach_single_file_controls(full: bool, edit_only: bool) -> Controls {
    Controls {
        show_edit: full || edit_only,
        show_delete: full,
        move_delete: !edit_only,
        count: if full { 2 } else { i32::from(edit_only) },
    }
}

#[no_mangle]
pub extern "C" fn tdesktop_attach_single_file_thumbed(has_thumb: bool, audio: bool) -> bool {
    has_thumb && !audio
}

#[no_mangle]
pub extern "C" fn tdesktop_attach_single_file_thumb_width(
    width: i32,
    height: i32,
    size: i32,
) -> i32 {
    if width > height {
        width * size / height
    } else {
        size
    }
}

#[no_mangle]
pub extern "C" fn tdesktop_attach_single_file_geometry(
    widget_width: i32,
    padding_left: i32,
    padding_right: i32,
    thumb_size: i32,
    thumb_skip: i32,
    check_size: i32,
    caption_offset: i32,
) -> Geometry {
    let left = center(widget_width, widget_width - padding_left - padding_right);
    Geometry {
        left,
        name_left: left + thumb_size + thumb_skip,
        check_offset: thumb_size - check_size,
        caption_top: thumb_size + caption_offset,
    }
}

#[no_mangle]
pub extern "C" fn tdesktop_attach_single_file_height(
    thumb_size: i32,
    caption_top: i32,
    caption_height: i32,
    has_caption: bool,
) -> i32 {
    if has_caption {
        caption_top + caption_height
    } else {
        thumb_size
    }
}

#[no_mangle]
pub extern "C" fn tdesktop_attach_single_file_buttons(
    widget_width: i32,
    padding_left: i32,
    padding_right: i32,
    right_skip: i32,
    internal_skip: i32,
    delete_width: i32,
    move_delete: bool,
) -> Buttons {
    let delete_right =
        right_skip + center(widget_width, widget_width - padding_left - padding_right);
    Buttons {
        edit_right: if move_delete {
            delete_right + internal_skip + delete_width
        } else {
            delete_right
        },
        delete_right,
    }
}

#[no_mangle]
pub extern "C" fn tdesktop_attach_single_file_widths(
    preview: i32,
    thumb_size: i32,
    thumb_skip: i32,
    button_width: i32,
    button_skip: i32,
    right_skip: i32,
    count: i32,
) -> Widths {
    let reserved = button_width * count + button_skip * count + right_skip;
    Widths {
        name: preview - thumb_size - thumb_skip - reserved,
        caption: preview - reserved,
    }
}

#[no_mangle]
pub extern "C" fn tdesktop_attach_single_file_set_rename(
    state: &mut Interaction,
    enabled: bool,
) -> bool {
    if state.rename_enabled == enabled {
        return false;
    }
    state.rename_enabled = enabled;
    if !enabled {
        state.name_pressed = false;
    }
    !enabled
}

#[no_mangle]
pub extern "C" fn tdesktop_attach_single_file_set_selectable(
    state: &mut Interaction,
    selectable: bool,
    full: bool,
) {
    state.selectable = selectable && full;
}

#[no_mangle]
pub extern "C" fn tdesktop_attach_single_file_over_name(state: &Interaction, inside: bool) -> bool {
    state.rename_enabled && !state.selection_mode && inside
}

#[no_mangle]
pub extern "C" fn tdesktop_attach_single_file_press(
    state: &mut Interaction,
    left: bool,
    control: bool,
    over_name: bool,
) {
    if left {
        if state.selectable && (state.selection_mode || control) {
            state.select_pressed = true;
        } else if over_name {
            state.name_pressed = true;
        }
    }
}

#[repr(i32)]
pub enum Release {
    None,
    Select,
    Rename,
}

#[no_mangle]
pub extern "C" fn tdesktop_attach_single_file_release(
    state: &mut Interaction,
    left: bool,
    inside: bool,
    over_name: bool,
) -> Release {
    let select = std::mem::take(&mut state.select_pressed);
    let rename = std::mem::take(&mut state.name_pressed);
    if !left {
        Release::None
    } else if select && inside {
        Release::Select
    } else if rename && over_name {
        Release::Rename
    } else {
        Release::None
    }
}
