use std::collections::{HashMap, HashSet};
use std::slice;

#[repr(C)]
pub struct Mention {
    user: usize,
    online: i32,
    source: u8,
    accessible: bool,
    username_prefix: bool,
    username_equal_length: bool,
    username_exact: bool,
    name_prefix: bool,
}

const MEMBER: u8 = 2;
const SORTED_MEMBER: u8 = 3;

unsafe fn input<'a, T>(data: *const T, len: usize) -> &'a [T] {
    if len == 0 {
        &[]
    } else {
        // The caller keeps the input alive for the duration of the call.
        unsafe { slice::from_raw_parts(data, len) }
    }
}

#[no_mangle]
pub unsafe extern "C" fn td_field_autocomplete_mentions(
    candidates: *const Mention,
    seeded: usize,
    len: usize,
    all: bool,
    order: *mut usize,
    sources: *mut u8,
) -> usize {
    let candidates = unsafe { input(candidates, len) };
    let mut positions = HashMap::new();
    let mut sorted = Vec::new();
    let mut rows = Vec::new();
    for (index, entry) in candidates.iter().enumerate() {
        let member = entry.source >= MEMBER;
        let matches = if member && entry.name_prefix {
            !entry.username_exact
        } else {
            entry.username_prefix && !entry.username_equal_length
        };
        if index >= seeded && !(entry.accessible && (all || matches)) {
            continue;
        }
        if let Some(&position) = positions.get(&entry.user) {
            if member {
                let row: &mut (usize, u8) = &mut rows[position];
                row.1 = MEMBER;
            }
        } else if entry.source == SORTED_MEMBER {
            sorted.push(index);
        } else {
            positions.insert(entry.user, rows.len());
            rows.push((index, entry.source));
        }
    }
    sorted.sort_by_key(|&index| candidates[index].online);
    for index in sorted.into_iter().rev() {
        if positions
            .insert(candidates[index].user, rows.len())
            .is_none()
        {
            rows.push((index, MEMBER));
        }
    }
    for (position, &(index, source)) in rows.iter().enumerate() {
        unsafe {
            order.add(position).write(index);
            sources.add(position).write(source);
        }
    }
    rows.len()
}

#[repr(C)]
pub struct Match {
    prefix: bool,
    equal_length: bool,
}

#[no_mangle]
pub unsafe extern "C" fn td_field_autocomplete_matches(
    matches: *const Match,
    len: usize,
    all: bool,
    exclude_equal_length: bool,
    order: *mut usize,
) -> usize {
    let mut count = 0;
    for (index, entry) in unsafe { input(matches, len) }.iter().enumerate() {
        if all || (entry.prefix && !(exclude_equal_length && entry.equal_length)) {
            unsafe { order.add(count).write(index) };
            count += 1;
        }
    }
    count
}

#[no_mangle]
pub unsafe extern "C" fn td_field_autocomplete_command_order(
    bots: usize,
    authors: *const usize,
    len: usize,
    order: *mut usize,
) {
    let mut seen = HashSet::new();
    for (position, index) in unsafe { input(authors, len) }
        .iter()
        .copied()
        .chain(0..bots)
        .filter(|&index| seen.insert(index))
        .enumerate()
    {
        unsafe { order.add(position).write(index) };
    }
}

#[no_mangle]
pub extern "C" fn td_field_autocomplete_with_username(has_username: bool, has_bots: bool) -> bool {
    has_username || has_bots
}

#[no_mangle]
pub extern "C" fn td_field_autocomplete_initial(
    mentions: i32,
    hashtags: i32,
    commands: i32,
    shortcut_edit: bool,
) -> i32 {
    if mentions == 0 && hashtags == 0 && commands == 0 {
        -1
    } else if commands > 1 && shortcut_edit {
        1
    } else {
        0
    }
}

#[repr(C)]
pub struct Selection {
    index: i32,
    handled: bool,
}

#[no_mangle]
pub extern "C" fn td_field_autocomplete_move(
    index: i32,
    count: i32,
    columns: i32,
    direction: i32,
    horizontal: bool,
) -> Selection {
    let direction = if horizontal {
        if columns > 0 {
            direction
        } else {
            0
        }
    } else {
        direction * columns.max(1)
    };
    if index < 0 || index >= count {
        let index = if direction < -1 {
            ((count - 1) / columns) * columns
        } else if direction < 0 {
            count - 1
        } else {
            0
        };
        Selection {
            index,
            handled: index >= 0 && index < count,
        }
    } else {
        Selection {
            index: bounded(index + direction, count),
            handled: true,
        }
    }
}

fn bounded(index: i32, count: i32) -> i32 {
    if index >= 0 && index < count {
        index
    } else {
        -1
    }
}

#[repr(C)]
pub struct Hit {
    index: i32,
    over_delete: bool,
}

#[no_mangle]
pub extern "C" fn td_field_autocomplete_hit(
    x: i32,
    y: i32,
    width: i32,
    count: i32,
    row_height: i32,
    columns: i32,
    padding: i32,
    cell_width: i32,
    cell_height: i32,
) -> Hit {
    if columns > 0 {
        let index = if x >= padding && y >= padding {
            ((y - padding) / cell_height) * columns + (x - padding) / cell_width
        } else {
            -1
        };
        Hit {
            index: bounded(index, count),
            over_delete: false,
        }
    } else {
        let index = bounded(y / row_height, count);
        Hit {
            index,
            over_delete: x >= width - row_height,
        }
    }
}

#[repr(i32)]
pub enum Action {
    None,
    Sticker,
    Mention,
    Hashtag,
    Command,
}

#[no_mangle]
pub extern "C" fn td_field_autocomplete_action(
    index: i32,
    enter: bool,
    mouse: bool,
    stickers: i32,
    mentions: i32,
    hashtags: i32,
    commands: i32,
) -> Action {
    if index < 0 || (enter && mouse) {
        return Action::None;
    }
    for (kind, count) in [
        (Action::Sticker, stickers),
        (Action::Mention, mentions),
        (Action::Hashtag, hashtags),
        (Action::Command, commands),
    ] {
        if count > 0 {
            return if index < count { kind } else { Action::None };
        }
    }
    Action::None
}

#[repr(C)]
pub struct ScrollRange {
    top: i32,
    bottom: i32,
}

#[no_mangle]
pub extern "C" fn td_field_autocomplete_scroll(
    index: i32,
    columns: i32,
    height: i32,
    padding: i32,
    bottom_skip: i32,
) -> ScrollRange {
    if columns == 0 {
        ScrollRange {
            top: index * height,
            bottom: (index + 1) * height,
        }
    } else {
        let row = index / columns;
        ScrollRange {
            top: row * height + if row == 0 { 0 } else { padding },
            bottom: padding + (row + 1) * height + bottom_skip,
        }
    }
}

#[no_mangle]
pub unsafe extern "C" fn td_field_autocomplete_sticker_reuse(
    previous: *const usize,
    previous_count: usize,
    current: *const usize,
    current_count: usize,
    destinations: *mut usize,
) {
    let mut first = HashMap::new();
    for (index, &document) in unsafe { input(current, current_count) }.iter().enumerate() {
        first.entry(document).or_insert(index);
    }
    for (index, document) in unsafe { input(previous, previous_count) }
        .iter()
        .enumerate()
    {
        let destination = first.get(document).copied().unwrap_or(current_count);
        unsafe { destinations.add(index).write(destination) };
    }
}
