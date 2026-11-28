// Private ABI shared with edit_caption_bridge.h.
const NO_ALBUM: i32 = 0;
const PHOTO_VIDEO: i32 = 1;
const MUSIC: i32 = 2;
const FILE: i32 = 3;

#[repr(u8)]
pub enum Replacement {
    Accept,
    Ignore,
    Sticker,
    AlbumError,
}

#[repr(u8)]
pub enum EditorAction {
    None,
    Draw,
    EditVideo,
}

#[repr(u8)]
pub enum DropTarget {
    Keep,
    Files,
    Image,
    None,
}

#[repr(u8)]
pub enum SaveFailure {
    Generic,
    NotModified,
    Empty,
}

#[no_mangle]
pub extern "C" fn tdesktop_edit_caption_album(
    photo_or_video: bool,
    document: bool,
    song: bool,
) -> i32 {
    if photo_or_video {
        PHOTO_VIDEO
    } else if !document {
        NO_ALBUM
    } else if song {
        MUSIC
    } else {
        FILE
    }
}

#[no_mangle]
pub extern "C" fn tdesktop_edit_caption_can_toggle(album: i32) -> bool {
    album == NO_ALBUM
}

#[no_mangle]
pub extern "C" fn tdesktop_edit_caption_compressed(album: i32, as_file: bool) -> bool {
    match album {
        NO_ALBUM => !as_file,
        PHOTO_VIDEO => true,
        _ => false,
    }
}

#[no_mangle]
pub extern "C" fn tdesktop_edit_caption_replacement(
    single_file: bool,
    sticker: bool,
    invalid_for_album: bool,
) -> Replacement {
    if !single_file {
        Replacement::Ignore
    } else if sticker {
        Replacement::Sticker
    } else if invalid_for_album {
        Replacement::AlbumError
    } else {
        Replacement::Accept
    }
}

#[no_mangle]
pub extern "C" fn tdesktop_edit_caption_editor_action(
    can_draw: bool,
    can_edit_video: bool,
) -> EditorAction {
    if can_draw {
        EditorAction::Draw
    } else if can_edit_video {
        EditorAction::EditVideo
    } else {
        EditorAction::None
    }
}

#[no_mangle]
pub extern "C" fn tdesktop_edit_caption_quality(available: bool, large_photos: bool) -> u8 {
    match (available, large_photos) {
        (false, _) => 0,
        (true, false) => 1,
        (true, true) => 2,
    }
}

#[no_mangle]
pub extern "C" fn tdesktop_edit_caption_drop_target(
    visual: bool,
    blocked: bool,
    as_file: bool,
) -> DropTarget {
    match (visual, blocked, as_file) {
        (true, _, true) => DropTarget::Files,
        (true, _, false) => DropTarget::Image,
        (false, true, _) => DropTarget::None,
        (false, false, _) => DropTarget::Keep,
    }
}

#[no_mangle]
pub extern "C" fn tdesktop_edit_caption_excess(length: i32, limit: i32) -> i32 {
    (length - limit).max(0)
}

#[no_mangle]
pub extern "C" fn tdesktop_edit_caption_save_failure(
    default_error: bool,
    not_modified: bool,
    empty: bool,
) -> SaveFailure {
    if default_error {
        SaveFailure::Generic
    } else if not_modified {
        SaveFailure::NotModified
    } else if empty {
        SaveFailure::Empty
    } else {
        SaveFailure::Generic
    }
}
