// This file is part of Telegram Desktop.
// See LEGAL for license and copyright information.

use std::ffi::c_void;

const VERSION_TAG: i32 = 0x7fff_ffff;
const VERSION: i32 = 6;
const SET_EMPTY: i32 = 0;
const SET_ID: i32 = 1;
const SET_EMOJI: i32 = 3;
const SET_MASKS: i32 = 4;

#[repr(i32)]
#[derive(Clone, Copy)]
pub enum Field {
    Id,
    Access,
    Date,
    FileReference,
    VersionTag,
    Version,
    Name,
    Mime,
    Dc,
    Size,
    Width,
    Height,
    Type,
    Alt,
    SetType,
    Duration,
    OldDuration,
    Premium,
    TextColor,
    Thumbnail,
    ThumbnailSize,
    VideoThumbnail,
    VideoThumbnailSize,
    InlinePath,
    InlineBytes,
}

#[repr(i32)]
pub enum StickerAttribute {
    Corrupt,
    None,
    Empty,
    Id,
    Masks,
    Emoji,
}

type ReadField = unsafe extern "C" fn(*mut c_void, Field) -> i64;
type WriteField = unsafe extern "C" fn(*mut c_void, Field, i32) -> i32;

const IDENTITY: [Field; 3] = [Field::Id, Field::Access, Field::Date];
const PROPERTIES: [Field; 7] = [
    Field::Name,
    Field::Mime,
    Field::Dc,
    Field::Size,
    Field::Width,
    Field::Height,
    Field::Type,
];

#[no_mangle]
pub unsafe extern "C" fn tdesktop_storage_document_read(
    context: *mut c_void,
    read: ReadField,
    app_version: i32,
    sticker_type: i32,
    has_set_info: i32,
    special_set: i32,
    duration: *mut i64,
) -> StickerAttribute {
    let read = |field| unsafe { read(context, field) };
    for field in IDENTITY {
        read(field);
    }
    let mut version = 0;
    if app_version >= 9061 {
        if app_version >= 1003013 {
            read(Field::FileReference);
        }
        if read(Field::VersionTag) == i64::from(VERSION_TAG) {
            version = read(Field::Version);
        }
    }
    let mut document_type = 0;
    for field in PROPERTIES {
        document_type = read(field);
    }

    let sticker = document_type == i64::from(sticker_type);
    let mut set_type = SET_EMPTY;
    if sticker {
        read(Field::Alt);
        set_type = read(Field::SetType) as i32;
    }
    let milliseconds = if version >= 6 {
        read(Field::Duration)
    } else if !sticker || version >= 3 {
        let seconds = read(Field::OldDuration) as i32;
        i64::from(if seconds < 0 {
            seconds
        } else {
            seconds.wrapping_mul(1000)
        })
    } else {
        -1
    };
    unsafe { *duration = milliseconds };
    if sticker && version >= 4 {
        read(Field::Premium);
        if version >= 5 {
            read(Field::TextColor);
        }
    }

    let attribute = if !sticker {
        StickerAttribute::None
    } else if set_type == SET_EMPTY {
        StickerAttribute::Empty
    } else if has_set_info == 0 {
        StickerAttribute::None
    } else if special_set != 0 {
        StickerAttribute::Empty
    } else {
        match set_type {
            SET_ID => StickerAttribute::Id,
            SET_MASKS => StickerAttribute::Masks,
            SET_EMOJI if version >= 5 => StickerAttribute::Emoji,
            SET_EMOJI => return StickerAttribute::Corrupt,
            _ => StickerAttribute::Empty,
        }
    };

    read(Field::Thumbnail);
    if version >= 1 {
        read(Field::ThumbnailSize);
        read(Field::VideoThumbnail);
        read(Field::VideoThumbnailSize);
        if version >= 2 {
            read(Field::InlinePath);
            read(Field::InlineBytes);
        }
    }
    attribute
}

#[no_mangle]
pub unsafe extern "C" fn tdesktop_storage_document_write_or_size(
    context: *mut c_void,
    transfer: WriteField,
    sizing: i32,
    has_sticker: i32,
    is_sticker_type: i32,
    is_emoji: i32,
    is_masks: i32,
    has_set_id: i32,
) -> i32 {
    let mut size = 0i32;
    let mut transfer = |field, value| {
        size = size.wrapping_add(unsafe { transfer(context, field, value) });
    };
    for field in IDENTITY {
        transfer(field, 0);
    }
    transfer(Field::FileReference, 0);
    transfer(Field::VersionTag, VERSION_TAG);
    transfer(Field::Version, VERSION);
    for field in PROPERTIES {
        transfer(field, 0);
    }
    if has_sticker != 0 {
        let set_type = if is_emoji != 0 {
            SET_EMOJI
        } else if is_masks != 0 {
            SET_MASKS
        } else if has_set_id != 0 {
            SET_ID
        } else {
            SET_EMPTY
        };
        transfer(Field::Alt, 0);
        transfer(Field::SetType, set_type);
    }
    if sizing == 0 {
        transfer(Field::Duration, 0);
        if is_sticker_type != 0 {
            transfer(Field::Premium, 0);
            transfer(Field::TextColor, 0);
        }
    } else if has_sticker == 0 {
        // Preserve the legacy estimate used for reserving the output buffer.
        transfer(Field::OldDuration, 0);
    }
    for field in [
        Field::Thumbnail,
        Field::ThumbnailSize,
        Field::VideoThumbnail,
        Field::VideoThumbnailSize,
        Field::InlinePath,
        Field::InlineBytes,
    ] {
        transfer(field, 0);
    }
    size
}
