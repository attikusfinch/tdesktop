/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
use crate::attach_prepare::tdesktop_attach_prepare_thumb_dimensions as valid_dimensions;
use std::ffi::c_void;

// Values follow Storage::MimeDataState.
const NONE: i32 = 0;
const FILES: i32 = 1;
const FILES_ARCHIVE: i32 = 2;
const PHOTO_FILES: i32 = 4;
const PHOTO_FILES_ARCHIVE: i32 = 5;
const MEDIA_FILES: i32 = 6;
const MEDIA_FILES_ARCHIVE: i32 = 7;
const IMAGE: i32 = 8;
const MEDIA: i32 = 9;
const FOLDER: i32 = 10;

// Flags returned by the native file probe in storage_media_prepare_bridge.h.
const DIRECTORY: u32 = 1;
const REGULAR: u32 = 2;
const SMALL_IMAGE: u32 = 4;
const MEDIA_NAME: u32 = 8;

#[no_mangle]
pub extern "C" fn tdesktop_storage_media_story_drag(state: i32) -> bool {
    matches!(
        state,
        IMAGE | MEDIA | PHOTO_FILES | PHOTO_FILES_ARCHIVE | MEDIA_FILES | MEDIA_FILES_ARCHIVE
    )
}

#[no_mangle]
pub extern "C" fn tdesktop_storage_media_classify_drag(
    context: *const c_void,
    count: usize,
    read: extern "C" fn(*const c_void, usize, bool, bool) -> u32,
) -> i32 {
    if count == 0 {
        return NONE;
    }
    let mut all_small_images = true;
    let mut all_media = true;
    for index in 0..count {
        let file = read(context, index, all_small_images, all_media);
        if file == DIRECTORY {
            return if count == 1 { FOLDER } else { NONE };
        }
        if file & REGULAR == 0 {
            return NONE;
        }
        all_small_images &= file & SMALL_IMAGE != 0;
        all_media &= file & MEDIA_NAME != 0;
    }
    if all_small_images {
        PHOTO_FILES
    } else if all_media {
        MEDIA_FILES
    } else if count > 1 {
        FILES_ARCHIVE
    } else {
        FILES
    }
}

#[repr(i32)]
pub enum ListAction {
    Directory,
    Empty,
    TooLarge,
    Prepare,
    Queue,
}

#[no_mangle]
pub extern "C" fn tdesktop_storage_media_list_action(
    directory: bool,
    readable_file: bool,
    size: i64,
    limit: i64,
    premium_limit: i64,
    premium: bool,
    prepared: usize,
    maximum: usize,
) -> ListAction {
    if directory {
        ListAction::Directory
    } else if !readable_file || size <= 0 {
        ListAction::Empty
    } else if size > premium_limit || (size > limit && !premium) {
        ListAction::TooLarge
    } else if prepared < maximum {
        ListAction::Prepare
    } else {
        ListAction::Queue
    }
}

#[repr(i32)]
pub enum DetailAction {
    Keep,
    ImageDimensions,
    AnimatedDimensions,
    Photo,
    Video,
    SilentVideo,
}

#[no_mangle]
pub extern "C" fn tdesktop_storage_media_image_action(
    animated: bool,
    image_or_empty_mime: bool,
    width: i32,
    height: i32,
) -> DetailAction {
    if animated {
        DetailAction::AnimatedDimensions
    } else if image_or_empty_mime && valid_dimensions(width, height) {
        DetailAction::Photo
    } else {
        DetailAction::ImageDimensions
    }
}

#[no_mangle]
pub extern "C" fn tdesktop_storage_media_video_action(
    has_audio: bool,
    width: i32,
    height: i32,
) -> DetailAction {
    if !valid_dimensions(width, height) {
        DetailAction::Keep
    } else if has_audio {
        DetailAction::Video
    } else {
        DetailAction::SilentVideo
    }
}

#[repr(i32)]
pub enum EditAction {
    Reject,
    Accept,
    CheckLocalFile,
}

#[no_mangle]
pub extern "C" fn tdesktop_storage_media_edit_action(
    count: usize,
    has_image: bool,
    album: i32,
) -> EditAction {
    // Checked by send_files_box_bridge.h.
    const PHOTO_VIDEO_ALBUM: i32 = 1;
    const MUSIC_ALBUM: i32 = 2;

    if count > 1 || (has_image && album == MUSIC_ALBUM) {
        EditAction::Reject
    } else if !has_image && count != 0 && album == PHOTO_VIDEO_ALBUM {
        EditAction::CheckLocalFile
    } else {
        EditAction::Accept
    }
}

#[no_mangle]
pub extern "C" fn tdesktop_storage_media_photo_editor_action(
    count: usize,
    has_image: bool,
) -> EditAction {
    if count > 1 {
        EditAction::Reject
    } else if has_image {
        EditAction::Accept
    } else if count == 1 {
        EditAction::CheckLocalFile
    } else {
        EditAction::Reject
    }
}

#[repr(C)]
pub struct ShownDimensions {
    width: i32,
    height: i32,
}

#[no_mangle]
pub extern "C" fn tdesktop_storage_media_shown_dimensions(
    width: i32,
    height: i32,
    limit: i32,
) -> ShownDimensions {
    if width <= limit && height <= limit {
        return ShownDimensions { width, height };
    }
    if width == 0 || height == 0 {
        return ShownDimensions {
            width: limit,
            height: limit,
        };
    }
    // QSize::scaled (KeepAspectRatio) compares after truncating the division.
    let scaled_width = i64::from(limit) * i64::from(width) / i64::from(height);
    if scaled_width <= i64::from(limit) {
        ShownDimensions {
            width: scaled_width as i32,
            height: limit,
        }
    } else {
        let scaled_height = i64::from(limit) * i64::from(height) / i64::from(width);
        ShownDimensions {
            width: limit,
            height: scaled_height as i32,
        }
    }
}

#[no_mangle]
pub extern "C" fn tdesktop_storage_media_photo_preview_width(
    preview_width: i32,
    scaled_width: i32,
    ratio: i32,
) -> i32 {
    preview_width.min(scaled_width) * ratio
}

#[no_mangle]
pub extern "C" fn tdesktop_storage_media_video_scale_first(width: i32, target_width: i32) -> bool {
    width > target_width
}
