/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/

// Keep the discriminants in sync with SelectorTab and TabbedSelectorMode.
const EMOJI: i32 = 0;
const STICKERS: i32 = 1;
const GIFS: i32 = 2;
const MASKS: i32 = 3;

const FULL: i32 = 0;
const CUSTOM_EMOJI_AND_GIFS: i32 = 4;
const STICKERS_ONLY: i32 = 5;
const STICKERS_AND_GIFS: i32 = 6;
const MEDIA_EDITOR: i32 = 7;
const STORIES_EDITOR: i32 = 8;
const CHAT_INTRO: i32 = 15;

#[repr(C)]
pub struct TabLayout {
    tabs: [i32; 3],
    count: i32,
}

#[no_mangle]
pub extern "C" fn td_tabbed_selector_tabs(mode: i32) -> TabLayout {
    let (tabs, count) = match mode {
        FULL => ([EMOJI, STICKERS, GIFS], 3),
        STORIES_EDITOR => ([STICKERS, EMOJI, GIFS], 3),
        MEDIA_EDITOR => ([STICKERS, MASKS, EMOJI], 2),
        STICKERS_ONLY | CHAT_INTRO => ([STICKERS, EMOJI, EMOJI], 1),
        STICKERS_AND_GIFS => ([STICKERS, GIFS, EMOJI], 2),
        CUSTOM_EMOJI_AND_GIFS => ([EMOJI, GIFS, EMOJI], 2),
        _ => ([EMOJI, EMOJI, EMOJI], 1),
    };
    TabLayout { tabs, count }
}

#[no_mangle]
pub extern "C" fn td_tabbed_selector_section_visible(tab: i32, masks_empty: bool) -> bool {
    tab != MASKS || !masks_empty
}

#[no_mangle]
pub extern "C" fn td_tabbed_selector_slider_width(width: i32, half_width: bool) -> i32 {
    if half_width {
        width / 2
    } else {
        width
    }
}

#[no_mangle]
pub extern "C" fn td_tabbed_selector_swipe(active: i32, count: i32, to_left: bool) -> i32 {
    if to_left && active > 0 {
        active - 1
    } else if !to_left && (active as usize) < (count as usize).wrapping_sub(1) {
        active + 1
    } else {
        -1
    }
}

#[repr(C)]
pub struct PanelOffsets {
    margin_top: i32,
    margin_bottom: i32,
    scroll_top: i32,
    scroll_bottom: i32,
    footer_top: i32,
}

#[no_mangle]
pub extern "C" fn td_tabbed_selector_offsets(
    height: i32,
    slider_height: i32,
    radius: i32,
    footer: i32,
    has_slider: bool,
    tabbed: bool,
    drop_down: bool,
    no_footer: bool,
) -> PanelOffsets {
    let top_footer = drop_down && !no_footer;
    let bottom_footer = !drop_down && !no_footer;
    let margin_top = if top_footer {
        slider_height + footer
    } else if has_slider {
        slider_height
    } else {
        radius
    };
    let margin_bottom = if bottom_footer { footer } else { radius };
    PanelOffsets {
        margin_top,
        margin_bottom,
        scroll_top: if tabbed {
            margin_top
        } else if top_footer {
            footer
        } else {
            0
        },
        scroll_bottom: if bottom_footer { margin_bottom } else { 0 },
        footer_top: if drop_down {
            slider_height
        } else {
            height - margin_bottom
        },
    }
}

#[repr(C)]
pub struct ScrollGeometry {
    width: i32,
    height: i32,
    inner_width: i32,
    scroll_first: bool,
}

#[no_mangle]
pub extern "C" fn td_tabbed_selector_scroll_geometry(
    width: i32,
    height: i32,
    old_height: i32,
    radius: i32,
    bar_width: i32,
    top: i32,
    bottom: i32,
) -> ScrollGeometry {
    let width = width - radius;
    ScrollGeometry {
        width,
        height: height - top - bottom,
        inner_width: width - bar_width,
        scroll_first: old_height > height,
    }
}

#[no_mangle]
pub extern "C" fn td_tabbed_selector_shadow_top(
    top: i32,
    height: i32,
    line_width: i32,
    drop_down: bool,
) -> i32 {
    if drop_down {
        top
    } else {
        top + (height - line_width)
    }
}

#[no_mangle]
pub extern "C" fn td_tabbed_selector_visible_bottom(top: i32, height: i32) -> i32 {
    top + height
}

#[repr(C)]
pub struct ScrollRequest {
    offset: i32,
    live: bool,
}

#[no_mangle]
pub extern "C" fn td_tabbed_selector_scroll_request(
    requested: i32,
    current: i32,
    offset: i32,
) -> ScrollRequest {
    ScrollRequest {
        offset,
        live: requested == current,
    }
}

#[repr(C)]
pub struct Transition {
    reset_offset: i32,
    change_tab: bool,
    section_icons: bool,
}

#[no_mangle]
pub extern "C" fn td_tabbed_selector_transition(
    current: i32,
    next: i32,
    section_icons: bool,
    drop_down: bool,
) -> Transition {
    Transition {
        reset_offset: 0,
        change_tab: current != next,
        section_icons: section_icons && !drop_down,
    }
}

#[repr(C)]
pub struct Slide {
    top: i32,
    width: i32,
    height: i32,
    left_to_right: bool,
}

#[no_mangle]
pub extern "C" fn td_tabbed_selector_slide(
    previous: i32,
    current: i32,
    drop_down: bool,
    footer_top: i32,
    scroll_top: i32,
    width: i32,
    height: i32,
    scale: i32,
) -> Slide {
    let top = if drop_down { footer_top } else { scroll_top };
    Slide {
        top: top * scale,
        width: width * scale,
        height: (height - top) * scale,
        left_to_right: previous > current,
    }
}
