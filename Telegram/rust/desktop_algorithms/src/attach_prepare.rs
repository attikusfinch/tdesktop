use std::ffi::c_void;

use crate::send_files_box::{
    tdesktop_send_files_caption_count as caption_count,
    tdesktop_send_files_caption_target as caption_target,
};

const NONE: i32 = 0;
const PHOTO: i32 = 1;
const VIDEO: i32 = 2;
const MUSIC: i32 = 3;
const FILE: i32 = 4;

const PHOTO_VIDEO_ALBUM: i32 = 1;
const MUSIC_ALBUM: i32 = 2;
const FILE_ALBUM: i32 = 3;

type ReadType = extern "C" fn(*const c_void, usize) -> i32;

fn media(file: i32) -> bool {
    matches!(file, PHOTO | VIDEO)
}

fn group_pair(first: i32, second: i32) -> bool {
    first != NONE
        && second != NONE
        && (first == second
            || matches!(
                (first, second),
                (PHOTO, VIDEO | FILE) | (VIDEO | FILE, PHOTO)
            ))
}

#[no_mangle]
pub extern "C" fn tdesktop_attach_prepare_slowmode(
    first: *const c_void,
    first_count: usize,
    second: *const c_void,
    second_count: usize,
    pending: bool,
    maximum: i32,
    read: ReadType,
) -> bool {
    let count = first_count + second_count;
    if pending || count > maximum as usize {
        return false;
    }
    if count < 2 {
        return true;
    }

    // Photos may join files or videos, but must not hide a file/video mix.
    let mut kind = NONE;
    for (list, len) in [(first, first_count), (second, second_count)] {
        for index in 0..len {
            let next = read(list, index);
            if next == NONE || (kind != NONE && !group_pair(kind, next)) {
                return false;
            }
            if kind == NONE || next != PHOTO {
                kind = next;
            }
        }
    }
    true
}

#[no_mangle]
pub extern "C" fn tdesktop_attach_prepare_add_caption(
    tgs: bool,
    sticker_mime: bool,
    compress: bool,
) -> bool {
    !tgs && caption_target(sticker_mime, compress)
}

#[no_mangle]
pub extern "C" fn tdesktop_attach_prepare_move_caption(
    list: *const c_void,
    count: usize,
    maximum: i32,
    sending_album: bool,
    compress: bool,
    read: ReadType,
) -> bool {
    if count > maximum as usize || !caption_count(count as i32, maximum) {
        return false;
    }
    if !sending_album || !compress {
        return count == 1;
    }
    (0..count).all(|index| media(read(list, index)))
}

#[no_mangle]
pub extern "C" fn tdesktop_attach_prepare_group_option(
    list: *const c_void,
    count: usize,
    slowmode: bool,
    read: ReadType,
) -> bool {
    if slowmode || count < 2 {
        return false;
    }
    let mut previous = NONE;
    for index in 0..count {
        let next = read(list, index);
        if group_pair(previous, next) {
            return true;
        }
        previous = next;
    }
    false
}

#[no_mangle]
pub extern "C" fn tdesktop_attach_prepare_photos_option(
    list: *const c_void,
    count: usize,
    slowmode: bool,
    read: ReadType,
) -> bool {
    (!slowmode || count == 1) && (0..count).any(|index| media(read(list, index)))
}

#[no_mangle]
pub extern "C" fn tdesktop_attach_prepare_spoiler(
    list: *const c_void,
    count: usize,
    compress: bool,
    read: ReadType,
) -> bool {
    (0..count).all(|index| {
        let file = read(list, index);
        file == VIDEO || (compress && file == PHOTO)
    })
}

#[no_mangle]
pub extern "C" fn tdesktop_attach_prepare_album(file: i32, photos: bool) -> i32 {
    match file {
        PHOTO if !photos => FILE_ALBUM,
        PHOTO | VIDEO => PHOTO_VIDEO_ALBUM,
        MUSIC => MUSIC_ALBUM,
        FILE => FILE_ALBUM,
        _ => NONE,
    }
}

#[no_mangle]
pub extern "C" fn tdesktop_attach_prepare_album_compatible(file: i32, album: i32) -> bool {
    match album {
        PHOTO_VIDEO_ALBUM => media(file),
        MUSIC_ALBUM => file == MUSIC,
        FILE_ALBUM => media(file) || file == FILE,
        _ => false,
    }
}

#[no_mangle]
pub extern "C" fn tdesktop_attach_prepare_thumb_dimensions(width: i32, height: i32) -> bool {
    let (width, height) = (i64::from(width), i64::from(height));
    width > 0 && height > 0 && width <= 20 * height && height <= 20 * width
}
