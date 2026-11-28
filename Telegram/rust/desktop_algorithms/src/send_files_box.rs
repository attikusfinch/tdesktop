// Discriminants are checked against the native types in send_files_box_bridge.h.
const PHOTO: i32 = 1;
const VIDEO: i32 = 2;
const MUSIC: i32 = 3;
const FILE: i32 = 4;

const NO_ALBUM: i32 = 0;
const PHOTO_VIDEO_ALBUM: i32 = 1;
const MUSIC_ALBUM: i32 = 2;
const FILE_ALBUM: i32 = 3;

#[repr(i32)]
pub enum InitialWay {
    CheckCurrent,
    Keep,
    Documents,
    CheckPhotos,
}

#[no_mangle]
pub extern "C" fn tdesktop_send_files_initial_way(
    override_photos: i32,
    only_one: bool,
) -> InitialWay {
    match override_photos {
        0 if only_one => InitialWay::Documents,
        0 => InitialWay::Keep,
        1 => InitialWay::CheckPhotos,
        _ => InitialWay::CheckCurrent,
    }
}

#[no_mangle]
pub extern "C" fn tdesktop_send_files_group_type(
    file_type: i32,
    separate: bool,
    group: bool,
    photos: bool,
) -> i32 {
    if separate || !group {
        return NO_ALBUM;
    }
    match file_type {
        MUSIC => MUSIC_ALBUM,
        PHOTO | VIDEO if photos => PHOTO_VIDEO_ALBUM,
        PHOTO | VIDEO | FILE => FILE_ALBUM,
        _ => NO_ALBUM,
    }
}

#[no_mangle]
pub extern "C" fn tdesktop_send_files_split(
    current: i32,
    next: i32,
    count: i32,
    maximum: i32,
) -> bool {
    (count > 0 && current != next) || (current != NO_ALBUM && count == maximum)
}

#[no_mangle]
pub extern "C" fn tdesktop_send_files_album(album: i32, count: i32) -> i32 {
    if count > 1 {
        album
    } else {
        NO_ALBUM
    }
}

#[no_mangle]
pub extern "C" fn tdesktop_send_files_preview_album(file_type: i32, separate: bool) -> bool {
    matches!(file_type, PHOTO | VIDEO) && !separate
}

#[no_mangle]
pub extern "C" fn tdesktop_send_files_skip_caption(
    photos: bool,
    file_type: i32,
    sticker: bool,
) -> bool {
    if photos {
        matches!(file_type, PHOTO | VIDEO)
    } else {
        sticker
    }
}

#[no_mangle]
pub extern "C" fn tdesktop_send_files_caption_count(count: i32, maximum: i32) -> bool {
    count >= 1 && count <= maximum
}

#[no_mangle]
pub extern "C" fn tdesktop_send_files_caption_first(album: i32) -> bool {
    album == PHOTO_VIDEO_ALBUM
}

#[no_mangle]
pub extern "C" fn tdesktop_send_files_caption_target(sticker: bool, photos: bool) -> bool {
    !sticker || photos
}

#[repr(i32)]
pub enum ConfirmAction {
    Send,
    RejectScheduledTtl,
    PickSchedule,
    Defer,
}

#[repr(i32)]
pub enum ConfirmFact {
    Scheduled,
    HasTtl,
    ScheduledOnly,
    Preparing,
}

// Query each native fact only when the corresponding branch can use it.
#[no_mangle]
pub extern "C" fn tdesktop_send_files_confirm(
    context: *const std::ffi::c_void,
    read: extern "C" fn(*const std::ffi::c_void, ConfirmFact) -> bool,
) -> ConfirmAction {
    if read(context, ConfirmFact::Scheduled) && read(context, ConfirmFact::HasTtl) {
        ConfirmAction::RejectScheduledTtl
    } else if read(context, ConfirmFact::ScheduledOnly) && !read(context, ConfirmFact::Scheduled) {
        ConfirmAction::PickSchedule
    } else if read(context, ConfirmFact::Preparing) {
        ConfirmAction::Defer
    } else {
        ConfirmAction::Send
    }
}
