/* Telegram Desktop Rust migration, GPL-3.0-or-later. api/api_peer_colors.cpp,
 * pinned f799b4f. Notices: https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL */

const INDEX_COUNT: usize = 64;
const PATTERN_COUNT: usize = 3;

#[repr(C)]
pub struct Row {
    index: u8,
    hidden: bool,
    has_light: bool,
    has_dark: bool,
    has_group: bool,
    has_channel: bool,
    group: i32,
    channel: i32,
    light: [u32; PATTERN_COUNT],
    dark: [u32; PATTERN_COUNT],
}

#[derive(Clone, Copy, Default)]
#[repr(C)]
pub struct Index {
    has_group: bool,
    has_channel: bool,
    group: i32,
    channel: i32,
    light: [u32; PATTERN_COUNT],
    dark: [u32; PATTERN_COUNT],
    // One-based offset in the response. Zero leaves the cached profile intact.
    profile_source: usize,
}

#[no_mangle]
pub extern "C" fn tdesktop_peer_colors_valid_index(index: i32) -> bool {
    (0..INDEX_COUNT as i32).contains(&index)
}

#[no_mangle]
pub extern "C" fn tdesktop_peer_colors_serialize(color: i32) -> u32 {
    (1 << 24) | color as u32
}

#[no_mangle]
pub unsafe extern "C" fn tdesktop_peer_colors_collect(
    rows: *const Row,
    count: usize,
    profile: bool,
    indices: *mut Index,
    suggested: *mut u8,
) -> usize {
    // The caller provides a full output table and space for one suggestion per
    // input row in message mode. Empty C++ vectors may have null data pointers.
    let indices = unsafe { &mut *indices.cast::<[Index; INDEX_COUNT]>() };
    *indices = [Index::default(); INDEX_COUNT];
    if count == 0 {
        return 0;
    }

    let rows = unsafe { std::slice::from_raw_parts(rows, count) };
    let mut suggested_count = 0;
    for (position, row) in rows.iter().enumerate() {
        let Some(index) = indices.get_mut(usize::from(row.index)) else {
            continue;
        };
        if profile {
            *index = Index {
                group: if row.has_group { row.group } else { 0 },
                channel: if row.has_channel { row.channel } else { 0 },
                profile_source: position + 1,
                ..Index::default()
            };
            continue;
        }

        if row.has_group {
            index.has_group = true;
            index.group = row.group;
        }
        if row.has_channel {
            index.has_channel = true;
            index.channel = row.channel;
        }
        if !row.hidden {
            unsafe { suggested.add(suggested_count).write(row.index) };
            suggested_count += 1;
        }
        if row.has_light {
            index.light = row.light;
            index.dark = if row.has_dark { row.dark } else { row.light };
        }
    }
    suggested_count
}

#[no_mangle]
pub extern "C" fn tdesktop_peer_colors_level(is_default: bool, has_level: bool, level: i32) -> i32 {
    if is_default {
        0
    } else if has_level {
        level
    } else {
        1
    }
}

#[no_mangle]
pub extern "C" fn tdesktop_peer_colors_profile_variant(night: bool) -> u8 {
    u8::from(night)
}
