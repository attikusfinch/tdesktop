/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
use std::ffi::c_void;

type Predicate = extern "C" fn(*const c_void) -> bool;

#[repr(u8)]
#[allow(dead_code)]
enum WebPageType {
    None = 0,
    Message = 1,
    Album = 2,
    Group = 3,
    GroupWithRequest = 4,
    GroupBoost = 5,
    Channel = 6,
    ChannelWithRequest = 7,
    ChannelBoost = 8,
    Giftcode = 9,
    Photo = 10,
    Video = 11,
    Document = 12,
    User = 13,
    Bot = 14,
    Profile = 15,
    BotApp = 16,
    WallPaper = 17,
    Theme = 18,
    Story = 19,
    StickerSet = 20,
    StoryAlbum = 21,
    GiftCollection = 22,
    Auction = 23,
    NewBot = 24,
    BotInvite = 25,
    ComposeAiTone = 26,
    Article = 27,
    ArticleWithIV = 28,
    VoiceChat = 29,
    Livestream = 30,
    ConferenceCall = 31,
    Factcheck = 32,
}

#[no_mangle]
pub unsafe extern "C" fn tdesktop_webpage_parse_type(
    data: *const u16,
    size: usize,
    has_embed: bool,
    has_iv: bool,
) -> u8 {
    use WebPageType::*;
    if has_embed {
        return Video as u8;
    }
    // The caller lends QString's UTF-16 buffer for this call.
    let units = if size == 0 {
        &[]
    } else {
        unsafe { std::slice::from_raw_parts(data, size) }
    };
    let types = [
        ("video", Video),
        ("gif", Video),
        ("photo", Photo),
        ("document", Document),
        ("profile", Profile),
        ("telegram_background", WallPaper),
        ("telegram_theme", Theme),
        ("telegram_story", Story),
        ("telegram_channel", Channel),
        ("telegram_channel_request", ChannelWithRequest),
        ("telegram_megagroup", Group),
        ("telegram_chat", Group),
        ("telegram_megagroup_request", GroupWithRequest),
        ("telegram_chat_request", GroupWithRequest),
        ("telegram_album", Album),
        ("telegram_message", Message),
        ("telegram_bot", Bot),
        ("telegram_voicechat", VoiceChat),
        ("telegram_livestream", Livestream),
        ("telegram_call", ConferenceCall),
        ("telegram_user", User),
        ("telegram_botapp", BotApp),
        ("telegram_channel_boost", ChannelBoost),
        ("telegram_group_boost", GroupBoost),
        ("telegram_giftcode", Giftcode),
        ("telegram_stickerset", StickerSet),
        ("telegram_story_album", StoryAlbum),
        ("telegram_collection", GiftCollection),
        ("telegram_auction", Auction),
        ("telegram_newbot", NewBot),
        ("telegram_botinvite", BotInvite),
        ("telegram_aicomposetone", ComposeAiTone),
    ];
    for (label, kind) in types {
        if units.len() == label.len() && units.iter().copied().eq(label.bytes().map(u16::from)) {
            return kind as u8;
        }
    }
    if has_iv {
        ArticleWithIV as u8
    } else {
        Article as u8
    }
}

#[no_mangle]
pub extern "C" fn tdesktop_webpage_ignore_iv(kind: u8) -> bool {
    kind == WebPageType::Message as u8 || kind == WebPageType::Album as u8
}

#[no_mangle]
pub extern "C" fn tdesktop_webpage_reject_pending(
    pending: i32,
    next: i32,
    page: *const c_void,
    has_url_or_failed: Predicate,
) -> bool {
    next != 0 && has_url_or_failed(page) && (pending == 0 || pending == next || next < -1)
}

#[no_mangle]
pub extern "C" fn tdesktop_webpage_fallback_site(
    context: *const c_void,
    has_description: Predicate,
    has_view_title: Predicate,
    has_url: Predicate,
) -> bool {
    has_description(context) && !has_view_title(context) && has_url(context)
}

#[no_mangle]
pub extern "C" fn tdesktop_webpage_media_flags(
    document: *const c_void,
    is_video_file: Predicate,
    has_photo: bool,
    collage: *const c_void,
    has_collage: Predicate,
    text_fields: u8,
    large: &mut bool,
    cover: &mut bool,
) {
    let has_document = !document.is_null();
    let allow_document = has_document && is_video_file(document) && has_photo;
    if (!allow_document && has_document) || has_collage(collage) || !has_photo || text_fields < 2 {
        *large = false;
    }
    if !has_document || !is_video_file(document) || !has_photo {
        *cover = false;
    }
}

#[no_mangle]
pub extern "C" fn tdesktop_webpage_clear_request(pending: i32, next: i32) -> bool {
    pending > 0 && next <= 0
}

#[no_mangle]
pub extern "C" fn tdesktop_webpage_small_photo(
    kind: u8,
    site: *const c_void,
    prefers_large_media: Predicate,
) -> bool {
    use WebPageType::*;
    if [Photo, Document, Story, Video]
        .into_iter()
        .any(|excluded| kind == excluded as u8)
    {
        return false;
    }
    kind == Profile as u8 || (!prefers_large_media(site) && kind != ArticleWithIV as u8)
}

const PHOTO: u32 = 0x1759c560;
const VIDEO: u32 = 0x7c8fe7b6;
const COVER: u32 = 0x39f23300;
const EMBED: u32 = 0xa8718dc5;
const EMBED_POST: u32 = 0xf259a80b;
const AUDIO: u32 = 0x804361ea;
const SLIDESHOW: u32 = 0x031f9590;
const COLLAGE: u32 = 0x65a0fa4d;

#[no_mangle]
pub extern "C" fn tdesktop_webpage_collage_block(kind: u32) -> u8 {
    match kind {
        PHOTO | VIDEO | COVER | EMBED | EMBED_POST | AUDIO => 1,
        SLIDESHOW => 2,
        COLLAGE => 3,
        _ => 0,
    }
}

#[no_mangle]
pub extern "C" fn tdesktop_webpage_extract_collage(
    context: *mut c_void,
    count: usize,
    kind_at: extern "C" fn(*const c_void, usize) -> u32,
    prepare: extern "C" fn(*mut c_void),
    append: extern "C" fn(*mut c_void, usize) -> bool,
) -> bool {
    if count < 2 || !(0..count).all(|i| matches!(kind_at(context, i), PHOTO | VIDEO)) {
        return false;
    }
    prepare(context);
    (0..count).all(|i| append(context, i))
}

#[no_mangle]
pub extern "C" fn tdesktop_webpage_collage_video(
    document: *const c_void,
    is_video_message: Predicate,
    is_video_file: Predicate,
    is_animation: Predicate,
) -> bool {
    !is_video_message(document) && (is_video_file(document) || is_animation(document))
}
