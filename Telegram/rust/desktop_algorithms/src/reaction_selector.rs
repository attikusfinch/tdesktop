/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
use std::ffi::c_int as Int;

#[repr(C)]
pub struct Width {
    columns: Int,
    rows: Int,
    recent_in_strip: Int,
    width: Int,
    small: bool,
    expand: bool,
}

#[no_mangle]
pub extern "C" fn td_reaction_selector_skip_left(
    count: Int,
    custom: bool,
    size: Int,
    min_width: Int,
    min_skip: Int,
) -> Int {
    ((min_width - (count + Int::from(custom)) * size) / 2).max(min_skip)
}

#[no_mangle]
pub extern "C" fn td_reaction_selector_width(
    desired: Int,
    limit: Int,
    skip: Int,
    size: Int,
    count: Int,
    custom: bool,
    strip: bool,
) -> Width {
    let max = count + Int::from(custom);
    let desired_columns = ((desired - 2 * skip + size - 1) / size).max(7);
    let possible = desired_columns.min((limit - 2 * skip) / size);
    let columns = if strip { possible.min(max) } else { 8 };
    let cut = max - columns;
    Width {
        columns,
        rows: (count + columns - 1) / columns,
        recent_in_strip: if strip && cut != 0 {
            count - cut - Int::from(!custom)
        } else {
            count
        },
        width: (2 * skip + columns * size).max(desired),
        small: possible - columns > 1,
        expand: columns < max || custom,
    }
}

#[no_mangle]
pub extern "C" fn td_reaction_selector_minimal_height(
    rows: Int,
    size: Int,
    stickers: Int,
    available_width: Int,
    sticker_min_width: Int,
    header: Int,
    search: Int,
    skip: Int,
    min_height: Int,
    radius: Int,
    padding: Int,
) -> Int {
    let mut inner = rows * size;
    if stickers != 0 {
        let columns = available_width / sticker_min_width;
        if columns != 0 {
            let rows = (stickers + columns - 1) / columns;
            inner += header + rows * (available_width / columns);
        }
    }
    skip + (inner + search).min(min_height) + radius + padding
}

#[repr(C)]
pub struct InitialGeometry {
    collapsed_top_skip: Int,
    top_add_on_expand: Int,
    width: Int,
    height: Int,
    left: Int,
    top: Int,
    outer_top: Int,
    bubble_bottom: Int,
}

#[no_mangle]
pub extern "C" fn td_reaction_selector_initial_width(
    parent_width: Int,
    skip: Int,
    columns: Int,
    size: Int,
    horizontal_margins: Int,
    transparent: bool,
) -> Int {
    if transparent {
        2 * skip + columns * size + horizontal_margins
    } else {
        parent_width
    }
}

#[no_mangle]
pub extern "C" fn td_reaction_selector_initial_geometry(
    parent_width: Int,
    width: Int,
    inner_top: Int,
    strip_height: Int,
    margin_top: Int,
    margin_bottom: Int,
    about: Int,
    categories_and_about: Int,
    bubble_height: Int,
    transparent: bool,
    expand_down: bool,
    rtl: bool,
) -> InitialGeometry {
    let collapsed_top_skip = if expand_down {
        about
    } else {
        categories_and_about
    };
    InitialGeometry {
        collapsed_top_skip,
        top_add_on_expand: categories_and_about - about,
        width,
        height: margin_top + about + strip_height + margin_bottom,
        left: if rtl { 0 } else { parent_width - width },
        top: inner_top - margin_top - if transparent { collapsed_top_skip } else { 0 },
        outer_top: collapsed_top_skip - about,
        bubble_bottom: if transparent {
            bubble_height - margin_bottom
        } else {
            0
        },
    }
}

#[repr(C)]
pub struct Expansion {
    top: Int,
    y: Int,
    height: Int,
    allowed: bool,
    resize: bool,
}

#[no_mangle]
pub extern "C" fn td_reaction_selector_expansion(
    parent_height: Int,
    y: Int,
    height: Int,
    opaque_added: Int,
    top_on_expand: Int,
    shift: Int,
    parent_grown: Int,
    height_limit: Int,
    special_top: Int,
) -> Expansion {
    let bottom = (parent_height - y + opaque_added + top_on_expand - shift - parent_grown)
        .min(height_limit)
        - height;
    Expansion {
        top: top_on_expand,
        y: y - top_on_expand + shift + parent_grown,
        height: height + top_on_expand + bottom - shift - parent_grown,
        allowed: bottom >= 0 && special_top + bottom > 0,
        resize: bottom > 0 || top_on_expand > 0,
    }
}

#[no_mangle]
pub extern "C" fn td_reaction_selector_hit(
    x: Int,
    y: Int,
    size: Int,
    height: Int,
    count: Int,
) -> Int {
    let index = x / size;
    if x >= 0 && y >= 0 && y < height && index < count {
        index
    } else {
        -1
    }
}

#[no_mangle]
pub extern "C" fn td_reaction_selector_visible(
    strip: bool,
    scheduled: bool,
    x: Int,
    y: Int,
    width: Int,
    height: Int,
) -> bool {
    !strip
        || scheduled
        || width <= 0
        || height <= 0
        || (x >= 0 && x < width && y >= 0 && y < height)
}

#[no_mangle]
pub extern "C" fn td_reaction_selector_select(index: Int, scheduled: bool) -> bool {
    index < 0 || !scheduled
}

#[repr(i32)]
pub enum Release {
    Ignore,
    Reset,
    Activate,
}

#[no_mangle]
pub extern "C" fn td_reaction_selector_release(
    early_right: bool,
    pressed: Int,
    hit: Int,
    right_over: bool,
) -> Release {
    if early_right {
        Release::Reset
    } else if pressed == hit || right_over {
        Release::Activate
    } else {
        Release::Ignore
    }
}

#[repr(i32)]
pub enum About {
    Keep,
    Restore,
    Hide,
}

#[no_mangle]
pub extern "C" fn td_reaction_selector_about(
    transparent: bool,
    was_appearing: bool,
    appearing: bool,
    buffered: bool,
    has_about: bool,
) -> About {
    if transparent && was_appearing && !appearing && buffered {
        About::Restore
    } else if transparent && !was_appearing && appearing && has_about {
        About::Hide
    } else {
        About::Keep
    }
}

#[repr(i32)]
pub enum Visibility {
    Keep,
    ShowAndRaise,
    Hide,
}

#[no_mangle]
pub extern "C" fn td_reaction_selector_visibility(
    appearing: bool,
    toggling: bool,
    hidden: bool,
) -> Visibility {
    if appearing && hidden {
        Visibility::ShowAndRaise
    } else if toggling && !hidden {
        Visibility::Hide
    } else {
        Visibility::Keep
    }
}

#[no_mangle]
pub extern "C" fn td_reaction_selector_menu_bottom(
    full_top: Int,
    height: Int,
    menu_shadow_top: Int,
    minimal_height: Int,
) -> Int {
    (minimal_height - (full_top + height - menu_shadow_top)).max(0)
}

#[no_mangle]
pub extern "C" fn td_reaction_selector_lower(appearing: bool, low: bool, lowers: bool) -> bool {
    !appearing && !low && lowers
}

#[repr(i32)]
pub enum Paint {
    Appearing,
    Collapsed,
    Expansion,
}

#[no_mangle]
pub extern "C" fn td_reaction_selector_paint(
    strip: bool,
    appearing: bool,
    transparent: bool,
    expanded: bool,
) -> Paint {
    if strip && appearing && transparent {
        Paint::Appearing
    } else if strip && !expanded {
        Paint::Collapsed
    } else {
        Paint::Expansion
    }
}

#[repr(C)]
pub struct Animation {
    progress: f64,
    radius: f64,
}

#[no_mangle]
pub extern "C" fn td_reaction_selector_animation(
    elapsed: f64,
    duration: f64,
    strip_height: Int,
    radius_end: f64,
    custom: bool,
) -> Animation {
    let progress = if elapsed >= duration {
        1.0
    } else {
        elapsed / duration
    };
    let radius_start = f64::from(strip_height) / 2.0;
    let radius = if custom {
        radius_start + progress * (radius_end - radius_start)
    } else {
        radius_start
    };
    Animation { progress, radius }
}

#[no_mangle]
pub extern "C" fn td_reaction_selector_shadow_skip(
    transparent: bool,
    categories: Int,
    radius: f64,
) -> f64 {
    let categories = f64::from(categories);
    if transparent && categories < radius {
        radius - (categories * (2.0 * radius - categories)).sqrt()
    } else {
        0.0
    }
}

#[repr(C)]
pub struct Point {
    x: Int,
    y: Int,
}

#[no_mangle]
pub extern "C" fn td_reaction_selector_chosen_origin(
    x: Int,
    y: Int,
    skip_x: Int,
    skip_y: Int,
    index: Int,
    size: Int,
    image_size: Int,
) -> Point {
    let inset = (size - image_size) / 2;
    Point {
        x: x + skip_x + index * size + inset,
        y: y + skip_y + inset,
    }
}
