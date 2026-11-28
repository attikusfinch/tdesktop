// This file is part of Telegram Desktop.
// For license and copyright information see the LEGAL file.

const AROUND: u8 = 0;
const BEFORE: u8 = 1;
const AFTER: u8 = 2;
const SHARED_MEDIA_LIMIT: i32 = 100;
const HISTORY_LIMIT: i32 = 50;
const MAX_REQUEST_OFFSET_ID: i64 = 0x3fff_ffff;

#[repr(C)]
pub struct SearchPageRequest {
    offset_id: i32,
    add_offset: i32,
    limit: i32,
}

#[repr(C)]
pub struct SearchPageBounds {
    from: i64,
    till: i64,
}

fn shared_media_limit(has_anchor: bool) -> i32 {
    if has_anchor {
        SHARED_MEDIA_LIMIT
    } else {
        0
    }
}

#[no_mangle]
pub extern "C" fn tg_search_global_limit(has_offset_peer: u8) -> i32 {
    shared_media_limit(has_offset_peer != 0)
}

#[no_mangle]
pub extern "C" fn tg_search_filtered_count(materialized: usize, retained: usize) -> i32 {
    // Both counts are bounded by the native QVector page length.
    (materialized - retained) as i32
}

#[no_mangle]
pub extern "C" fn tg_search_page_request(
    anchor: i64,
    direction: u8,
    history: u8,
) -> SearchPageRequest {
    let limit = if history != 0 {
        HISTORY_LIMIT
    } else {
        shared_media_limit(anchor != 0)
    };
    let offset = anchor.saturating_add((direction == AFTER) as i64);
    let add_offset = match direction {
        AROUND => -limit / 2,
        AFTER => -limit,
        _ => 0,
    };
    SearchPageRequest {
        offset_id: offset.clamp(0, MAX_REQUEST_OFFSET_ID) as i32,
        add_offset,
        limit,
    }
}

#[no_mangle]
pub unsafe extern "C" fn tg_search_extend_bounds(
    bounds: &mut SearchPageBounds,
    ids: *const i64,
    length: usize,
) {
    if length == 0 {
        return;
    }
    // The native parser supplies a populated prefix of its stack buffer.
    for &id in unsafe { std::slice::from_raw_parts(ids, length) } {
        bounds.from = bounds.from.min(id);
        bounds.till = bounds.till.max(id);
    }
}

#[no_mangle]
pub extern "C" fn tg_search_finish_bounds(
    bounds: &mut SearchPageBounds,
    anchor: i64,
    server_max: i64,
    direction: u8,
    has_matches: u8,
) {
    if anchor == 0 || has_matches != 0 {
        return;
    }
    if direction == AROUND || direction == BEFORE {
        bounds.from = 0;
    }
    if direction == AROUND || direction == AFTER {
        bounds.till = server_max;
    }
}
