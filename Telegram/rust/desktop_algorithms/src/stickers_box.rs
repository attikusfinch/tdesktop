const INSTALLED: i32 = 0;
const FEATURED: i32 = 1;
const ARCHIVED: i32 = 2;
const MASKS: i32 = 4;

#[repr(u8)]
pub enum Selection {
    Ignore,
    Choose,
    Preview,
    PreviewGroup,
}

#[no_mangle]
pub extern "C" fn tdesktop_stickers_box_tabs(
    installed: bool,
    masks: bool,
    featured: bool,
    archived: bool,
    has_featured: bool,
    has_archived: bool,
    section: i32,
) -> i32 {
    (i32::from(installed) << INSTALLED)
        | (i32::from(masks) << MASKS)
        | (i32::from(featured && (has_featured || section == FEATURED)) << FEATURED)
        | (i32::from(archived && (has_archived || section == ARCHIVED)) << ARCHIVED)
}

#[no_mangle]
pub extern "C" fn tdesktop_stickers_box_hidden(section: i32, index: isize) -> bool {
    index < 0 && matches!(section, FEATURED | ARCHIVED | MASKS)
}

#[no_mangle]
pub extern "C" fn tdesktop_stickers_box_archive_limit(
    first: bool,
    available: bool,
    finished: bool,
    pending: bool,
) -> i32 {
    if !available || pending {
        0
    } else if first {
        10
    } else if finished {
        0
    } else {
        30
    }
}

#[repr(u8)]
pub enum ArchiveEdit {
    Keep,
    Append,
    MoveToEnd,
}

#[no_mangle]
pub extern "C" fn tdesktop_stickers_box_archive_edit(index: isize, size: isize) -> ArchiveEdit {
    if index < 0 {
        ArchiveEdit::Append
    } else if index == size - 1 {
        ArchiveEdit::Keep
    } else {
        ArchiveEdit::MoveToEnd
    }
}

#[no_mangle]
pub extern "C" fn tdesktop_stickers_box_archive_finished(
    empty_page: bool,
    changed_sets: bool,
    has_offset: bool,
) -> bool {
    empty_page || (!changed_sets && has_offset)
}

#[no_mangle]
pub extern "C" fn tdesktop_stickers_box_installed(
    installed: bool,
    archived: bool,
    removed: bool,
) -> bool {
    installed && !archived && !removed
}

#[no_mangle]
pub extern "C" fn tdesktop_stickers_box_selection(
    has_row: bool,
    recent: bool,
    group: bool,
    selected_group: bool,
) -> Selection {
    if has_row {
        if recent {
            Selection::Ignore
        } else if group {
            Selection::Choose
        } else {
            Selection::Preview
        }
    } else if selected_group {
        Selection::PreviewGroup
    } else {
        Selection::Ignore
    }
}

#[no_mangle]
pub extern "C" fn tdesktop_stickers_box_restore_order(
    installed: bool,
    masks: bool,
    active_featured: bool,
) -> bool {
    installed || masks || active_featured
}

#[no_mangle]
pub extern "C" fn tdesktop_stickers_box_save_row(
    archived: bool,
    removed: bool,
    recent: bool,
) -> bool {
    !archived && !removed && !recent
}

/// The caller supplies two readable ID arrays and one disjoint writable index
/// array, valid for the supplied lengths throughout the call.
#[no_mangle]
pub unsafe extern "C" fn tdesktop_stickers_box_order(
    ids: *const u64,
    indices: *mut usize,
    size: usize,
    order: *const u64,
    order_size: usize,
) {
    if size == 0 || order_size == 0 {
        return;
    }
    let ids = unsafe { std::slice::from_raw_parts(ids, size) };
    let indices = unsafe { std::slice::from_raw_parts_mut(indices, size) };
    let order = unsafe { std::slice::from_raw_parts(order, order_size) };
    for (index, slot) in indices.iter_mut().enumerate() {
        *slot = index;
    }
    for id in order {
        if let Some(index) = indices.iter().position(|&index| ids[index] == *id) {
            indices[index..].rotate_left(1);
        }
    }
}

#[no_mangle]
pub extern "C" fn tdesktop_stickers_box_near_end(
    scroll_top: i32,
    scroll_height: i32,
    scroll_top_max: i32,
    preload_heights: i32,
) -> bool {
    i64::from(scroll_top) + i64::from(preload_heights) * i64::from(scroll_height)
        >= i64::from(scroll_top_max)
}
