/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
use std::slice;

const UNKNOWN: u8 = 0;
const PHOTO: u8 = 1;
const VIDEO: u8 = 2;
const AUDIO: u8 = 3;
const STICKER: u8 = 4;
const FILE: u8 = 5;
const GIF: u8 = 6;
const ARTICLE: u8 = 7;
const CONTACT: u8 = 8;
const GEO: u8 = 9;
const VENUE: u8 = 10;
const GAME: u8 = 11;
const WIDGET: u8 = 12;

#[no_mangle]
pub unsafe extern "C" fn td_inline_bot_result_type(
    data: *const u8,
    size: usize,
    widget: bool,
) -> u8 {
    if widget {
        return WIDGET;
    }
    if size == 0 {
        return UNKNOWN;
    }
    let name = unsafe { slice::from_raw_parts(data, size) };
    match name {
        b"photo" => PHOTO,
        b"video" => VIDEO,
        b"audio" | b"voice" => AUDIO,
        b"sticker" => STICKER,
        b"file" => FILE,
        b"gif" => GIF,
        b"article" => ARTICLE,
        b"contact" => CONTACT,
        b"geo" => GEO,
        b"venue" => VENUE,
        b"game" => GAME,
        _ => UNKNOWN,
    }
}

#[repr(u8)]
pub enum MediaAuto {
    Photo,
    Game,
    File,
    Reject,
    MissingDocument,
}

#[no_mangle]
pub extern "C" fn td_inline_bot_media_auto(type_id: u8, photo: bool, document: bool) -> MediaAuto {
    match (type_id, photo, document) {
        (PHOTO, true, _) => MediaAuto::Photo,
        (PHOTO, false, _) | (AUDIO | FILE | STICKER | GIF, _, false) => MediaAuto::Reject,
        (GAME, _, _) => MediaAuto::Game,
        (_, _, true) => MediaAuto::File,
        _ => MediaAuto::MissingDocument,
    }
}

#[repr(u8)]
pub enum AudioAttribute {
    Missing,
    Music,
    Voice,
}

const ANIMATION_FILENAME: u32 = 1 << 0;
const ANIMATION_MP4_FILENAME: u32 = 1 << 1;
const ANIMATED: u32 = 1 << 2;
const MARK_VOICE: u32 = 1 << 3;
const AUDIO_FILENAME: u32 = 1 << 4;

#[no_mangle]
pub extern "C" fn td_inline_bot_adjust_attributes(
    type_id: u8,
    filename: bool,
    animated: bool,
    audio: AudioAttribute,
    mp4: bool,
    ogg: bool,
) -> u32 {
    match type_id {
        GIF => {
            let name = match (filename, mp4) {
                (true, _) => 0,
                (false, true) => ANIMATION_MP4_FILENAME,
                (false, false) => ANIMATION_FILENAME,
            };
            name | if animated { 0 } else { ANIMATED }
        }
        AUDIO => match (audio, ogg, filename) {
            (AudioAttribute::Music, true, _) => MARK_VOICE,
            (AudioAttribute::Music, false, false) => AUDIO_FILENAME,
            _ => 0,
        },
        _ => 0,
    }
}

#[repr(u8)]
pub enum Choose {
    Send,
    Wait,
    Load,
    Cancel,
}

#[no_mangle]
pub extern "C" fn td_inline_bot_choose(
    gif: bool,
    ready: bool,
    using_thumbnail: bool,
    loading: bool,
) -> Choose {
    if ready {
        Choose::Send
    } else if using_thumbnail {
        Choose::Wait
    } else if !loading {
        Choose::Load
    } else if gif {
        Choose::Cancel
    } else {
        Choose::Wait
    }
}
