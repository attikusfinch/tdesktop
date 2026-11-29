// This file is part of Telegram Desktop.
// For license and copyright information see https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL.

use std::ffi::c_void;

const ROWS_PER_PAGE: i32 = 50;
const PREFETCH_PAGES: i32 = 2;

#[derive(PartialEq, Eq)]
#[repr(i32)]
pub enum RecentViewsType {
    Other,
    SelfPeer,
    Channel,
    Changelog,
}

#[repr(i32)]
pub enum PeerFlag {
    SelfPeer,
    Broadcast,
    Service,
}

#[repr(i32)]
pub enum RepostStatus {
    Date,
    Edited,
    Commented,
}

#[repr(i32)]
pub enum SummaryText {
    Reactions,
    Views,
    ViewsWithReactions,
    NoViews,
}

#[repr(i32)]
pub enum RowSource {
    Entry,
    Repost,
    Forward,
}

#[repr(C)]
pub struct RowPresentation {
    date: RowSource,
    kind: RowSource,
}

#[repr(C)]
pub struct InitialRows {
    entries: i32,
    placeholders: i32,
    counted: i32,
}

#[repr(C)]
pub struct PartsGeometry {
    x: i32,
    y: i32,
    width: i32,
    height: i32,
    userpics_x: i32,
    userpics_y: i32,
    text_x: i32,
    text_y: i32,
}

type ReadPeerFlag = extern "C" fn(*const c_void, PeerFlag) -> bool;
type ReadFlag = extern "C" fn(*const c_void) -> bool;

#[no_mangle]
pub extern "C" fn tdesktop_story_recent_views_type(
    stream: bool,
    peer: *const c_void,
    read: ReadPeerFlag,
) -> RecentViewsType {
    if stream {
        RecentViewsType::Other
    } else if read(peer, PeerFlag::SelfPeer) {
        RecentViewsType::SelfPeer
    } else if read(peer, PeerFlag::Broadcast) {
        RecentViewsType::Channel
    } else if read(peer, PeerFlag::Service) {
        RecentViewsType::Changelog
    } else {
        RecentViewsType::Other
    }
}

#[no_mangle]
pub extern "C" fn tdesktop_story_recent_views_rights(
    creator: bool,
    channel: *const c_void,
    read_admin: ReadFlag,
) -> bool {
    creator || read_admin(channel)
}

#[no_mangle]
pub extern "C" fn tdesktop_story_recent_views_repost_status(
    modified: bool,
    repost: *const c_void,
    read_caption: ReadFlag,
) -> RepostStatus {
    if modified {
        RepostStatus::Edited
    } else if read_caption(repost) {
        RepostStatus::Commented
    } else {
        RepostStatus::Date
    }
}

#[no_mangle]
pub extern "C" fn tdesktop_story_recent_views_show_summary(
    kind: RecentViewsType,
    can_view_reactions: bool,
    reactions: i32,
    forwards: i32,
) -> bool {
    kind == RecentViewsType::SelfPeer || (can_view_reactions && (reactions > 0 || forwards > 0))
}

#[no_mangle]
pub extern "C" fn tdesktop_story_recent_views_summary_text(
    kind: RecentViewsType,
    views: i32,
    reactions: i32,
) -> SummaryText {
    if kind == RecentViewsType::Channel {
        SummaryText::Reactions
    } else if views == 0 {
        SummaryText::NoViews
    } else if reactions != 0 {
        SummaryText::ViewsWithReactions
    } else {
        SummaryText::Views
    }
}

#[no_mangle]
pub extern "C" fn tdesktop_story_recent_views_has_footer(kind: RecentViewsType) -> bool {
    matches!(kind, RecentViewsType::Channel | RecentViewsType::Changelog)
}

#[no_mangle]
pub extern "C" fn tdesktop_story_recent_views_has_menu(
    kind: RecentViewsType,
    list_empty: bool,
) -> bool {
    kind == RecentViewsType::Channel || !list_empty
}

#[no_mangle]
pub extern "C" fn tdesktop_story_recent_views_row(repost: bool, forward: bool) -> RowPresentation {
    RowPresentation {
        date: if repost {
            RowSource::Repost
        } else if forward {
            RowSource::Forward
        } else {
            RowSource::Entry
        },
        kind: if forward {
            RowSource::Forward
        } else if repost {
            RowSource::Repost
        } else {
            RowSource::Entry
        },
    }
}

#[no_mangle]
pub extern "C" fn tdesktop_story_recent_views_parts_geometry(
    outer_x: i32,
    outer_y: i32,
    outer_width: i32,
    outer_height: i32,
    userpics_width: i32,
    userpics_height: i32,
    text_width: i32,
    text_height: i32,
    skip: i32,
    top_offset: i32,
) -> PartsGeometry {
    let width = (userpics_width + skip + text_width).min(outer_width);
    let x = outer_x + (outer_width - width) / 2;
    let userpics_y = outer_y + (outer_height - userpics_height) / 2 + top_offset;
    let text_y = outer_y + (outer_height - text_height) / 2 + top_offset;
    let y = userpics_y.min(text_y);
    PartsGeometry {
        x: x - skip,
        y,
        width: width + 2 * skip,
        height: userpics_height.max(text_height),
        userpics_x: skip,
        userpics_y: userpics_y - y,
        text_x: userpics_width + 2 * skip,
        text_y: text_y - y,
    }
}

#[no_mangle]
pub extern "C" fn tdesktop_story_recent_views_initial_limit() -> i32 {
    ROWS_PER_PAGE * 2
}

#[no_mangle]
pub extern "C" fn tdesktop_story_recent_views_initial_rows(size: usize, total: i32) -> InitialRows {
    let target = total.min(ROWS_PER_PAGE);
    // The original loop inserts the first loaded row even for a nonpositive total.
    let entries = size.min(target.max(1) as usize) as i32;
    InitialRows {
        entries,
        placeholders: target.max(entries) - entries,
        // The first count notification uses the loaded size, independently of total.
        counted: (size as i32).min(ROWS_PER_PAGE),
    }
}

#[no_mangle]
pub extern "C" fn tdesktop_story_recent_views_load_near_end(
    count: i32,
    row_height: i32,
    scroll_top: i32,
    menu_height: i32,
) -> bool {
    count * row_height < scroll_top + menu_height * PREFETCH_PAGES
}

#[no_mangle]
pub extern "C" fn tdesktop_story_recent_views_tail_limit(elements: usize) -> i32 {
    (elements + ROWS_PER_PAGE as usize) as i32
}

#[no_mangle]
pub extern "C" fn tdesktop_story_recent_views_tail_rows(
    elements: usize,
    size: usize,
    placeholders: i32,
) -> i32 {
    if size <= elements {
        0
    } else {
        (placeholders + ROWS_PER_PAGE).min((size - elements) as i32)
    }
}
