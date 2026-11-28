/*
 * Policy migrated from Telegram Desktop's data/data_auto_download.cpp.
 * License and notices: https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
 */

type Row = [i32; 7];
type Table = [Row; 3];

const CHANNEL: usize = 2;
const PHOTO: usize = 0;
const PLAY_VIDEO: usize = 1;
const VOICE_MESSAGE: usize = 2;
const PLAY_VIDEO_MESSAGE: usize = 3;
const MUSIC: usize = 4;
const PLAY_GIF: usize = 5;
const FILE: usize = 6;
const AUTOPLAY: [usize; 3] = [PLAY_GIF, PLAY_VIDEO, PLAY_VIDEO_MESSAGE];

const DOCUMENT: u32 = 0;
const PHOTO_MEDIA: u32 = 1;
const PLAY_DOCUMENT: u32 = 2;
const PLAY_PHOTO: u32 = 3;

const STICKER: u32 = 1 << 0;
const GIFV: u32 = 1 << 1;
const VOICE: u32 = 1 << 2;
const VIDEO_MESSAGE: u32 = 1 << 3;
const SONG: u32 = 1 << 4;
const VIDEO: u32 = 1 << 5;
const HAS_VIDEO: u32 = 1 << 6;

const FORCE_ALLOW: i32 = 1;
const FORCE_DENY: i32 = 2;
const DEFAULT_SIZE: i32 = 8 * 1024 * 1024;
const AUTOPLAY_SIZE: i32 = 50 * 1024 * 1024;
const MAX_LIMIT: u32 = 8000 * 512 * 1024;

fn defaults(source: usize) -> Row {
    let file = if source == CHANNEL { 0 } else { DEFAULT_SIZE };
    [
        DEFAULT_SIZE,
        AUTOPLAY_SIZE,
        DEFAULT_SIZE,
        AUTOPLAY_SIZE,
        file,
        AUTOPLAY_SIZE,
        file,
    ]
}

fn effective_limit(row: &Row, source: usize, kind: usize) -> i64 {
    let limit = row[kind];
    if limit == -1 {
        i64::from(defaults(source)[kind])
    } else {
        i64::from(limit as u32)
    }
}

fn is_streamed(kind: usize) -> bool {
    matches!(kind, VOICE_MESSAGE | MUSIC)
}

fn allows(row: &Row, source: usize, kind: usize, size: i64, force: bool) -> bool {
    if is_streamed(kind) {
        return false;
    }
    let limit = effective_limit(row, source, kind);
    let limit = if force && limit == 0 {
        i64::from(defaults(source)[kind])
    } else {
        limit
    };
    limit > 0 && size <= limit
}

fn document_exemption(flags: u32, peer_override: i32) -> Option<bool> {
    if flags & STICKER != 0 {
        Some(true)
    } else if peer_override == FORCE_DENY {
        Some(false)
    } else if flags & GIFV != 0 {
        Some(true)
    } else if flags & (VOICE | VIDEO_MESSAGE | SONG | VIDEO) != 0 {
        Some(false)
    } else {
        None
    }
}

// These entry points borrow the fixed-size arrays documented in the private
// C++ header. C++ validates source and type indices before passing a row.
#[unsafe(no_mangle)]
pub unsafe extern "C" fn tg_auto_download_defaults(row: *mut i32, source: i32) {
    *row.cast::<Row>() = defaults(source as usize);
}

#[unsafe(no_mangle)]
pub unsafe extern "C" fn tg_auto_download_limit(row: *const i32, source: i32, kind: i32) -> i64 {
    effective_limit(&*row.cast::<Row>(), source as usize, kind as usize)
}

#[unsafe(no_mangle)]
pub unsafe extern "C" fn tg_auto_download_should(
    row: *const i32,
    source: i32,
    kind: i32,
    size: i64,
) -> u8 {
    u8::from(allows(
        &*row.cast::<Row>(),
        source as usize,
        kind as usize,
        size,
        false,
    ))
}

#[unsafe(no_mangle)]
pub unsafe extern "C" fn tg_auto_download_has_enabled(row: *const i32, source: i32) -> u8 {
    let row = &*row.cast::<Row>();
    u8::from((0..row.len()).any(|kind| allows(row, source as usize, kind, 1, false)))
}

#[unsafe(no_mangle)]
pub unsafe extern "C" fn tg_auto_download_media(
    row: *const i32,
    source: i32,
    peer_override: i32,
    media: u32,
    flags: u32,
    size: i64,
) -> u8 {
    let row = &*row.cast::<Row>();
    let allows = |kind| {
        allows(
            row,
            source as usize,
            kind,
            size,
            peer_override == FORCE_ALLOW,
        )
    };
    let allowed = match media {
        DOCUMENT => document_exemption(flags, peer_override).unwrap_or_else(|| allows(FILE)),
        PHOTO_MEDIA => peer_override != FORCE_DENY && allows(PHOTO),
        PLAY_DOCUMENT => {
            flags & STICKER != 0
                || (peer_override != FORCE_DENY
                    && allows(if flags & VIDEO != 0 {
                        PLAY_VIDEO
                    } else if flags & VIDEO_MESSAGE != 0 {
                        PLAY_VIDEO_MESSAGE
                    } else {
                        PLAY_GIF
                    }))
        }
        PLAY_PHOTO => {
            flags & HAS_VIDEO != 0
                && peer_override != FORCE_DENY
                && AUTOPLAY.into_iter().any(allows)
        }
        _ => false,
    };
    u8::from(allowed)
}

#[unsafe(no_mangle)]
pub unsafe extern "C" fn tg_auto_download_document_without_peer(
    table: *const i32,
    flags: u32,
    size: i64,
) -> u8 {
    let table = &*table.cast::<Table>();
    u8::from(document_exemption(flags, 0).unwrap_or_else(|| {
        table
            .iter()
            .enumerate()
            .any(|(source, row)| allows(row, source, FILE, size, false))
    }))
}

#[unsafe(no_mangle)]
pub unsafe extern "C" fn tg_auto_download_disable_autoplay(table: *mut i32) {
    for row in &mut *table.cast::<Table>() {
        for kind in AUTOPLAY {
            row[kind] = 0;
        }
    }
}

#[unsafe(no_mangle)]
pub extern "C" fn tg_auto_download_supported_version(version: i32) -> u8 {
    u8::from(matches!(version, 1..=3))
}

#[unsafe(no_mangle)]
pub unsafe extern "C" fn tg_auto_download_normalize(table: *mut i32, version: i32) -> u8 {
    let table = &mut *table.cast::<Table>();
    if table
        .iter()
        .flatten()
        .any(|&limit| limit != -1 && limit as u32 > MAX_LIMIT)
    {
        return 0;
    }
    if version == 1 {
        for (source, row) in table.iter_mut().enumerate() {
            for kind in AUTOPLAY {
                row[kind] = effective_limit(row, source, kind).max(i64::from(AUTOPLAY_SIZE)) as i32;
            }
        }
    }
    1
}

#[unsafe(no_mangle)]
pub extern "C" fn tg_auto_download_decode_override(value: i32) -> i32 {
    match value {
        FORCE_ALLOW | FORCE_DENY => value,
        _ => 0,
    }
}
