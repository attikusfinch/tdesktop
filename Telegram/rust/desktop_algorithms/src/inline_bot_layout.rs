/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
use std::slice;

#[repr(C)]
pub struct InlineBotLayoutSize {
    width: i32,
    height: i32,
}

#[no_mangle]
pub unsafe extern "C" fn tdesktop_inline_group_ends(
    full_lines: *const u8,
    count: usize,
    ends: *mut usize,
) -> usize {
    if count == 0 {
        return 0;
    }
    let full_lines = unsafe { slice::from_raw_parts(full_lines, count) };
    let ends = unsafe { slice::from_raw_parts_mut(ends, count) };
    let mut groups = 0;
    let mut start = 0;
    for (index, &full_line) in full_lines.iter().enumerate() {
        if full_line == 0 {
            continue;
        }
        if start != index {
            ends[groups] = index;
            groups += 1;
        }
        start = index + 1;
        ends[groups] = start;
        groups += 1;
    }
    if start != count {
        ends[groups] = count;
        groups += 1;
    }
    groups
}

fn wider_than(size: &InlineBotLayoutSize, cell: &InlineBotLayoutSize) -> bool {
    i64::from(size.width) * i64::from(cell.height) > i64::from(size.height) * i64::from(cell.width)
}

fn scale(value: i32, target: i32, source: i32) -> i32 {
    (i64::from(value) * i64::from(target) / i64::from(source)) as i32
}

#[no_mangle]
pub extern "C" fn tdesktop_inline_scale_down(
    mut size: InlineBotLayoutSize,
    bounds: InlineBotLayoutSize,
) -> InlineBotLayoutSize {
    if wider_than(&size, &bounds) {
        if size.height > bounds.height {
            size.width = scale(size.width, bounds.height, size.height);
            size.height = bounds.height;
        }
    } else if size.width > bounds.width {
        size.height = scale(size.height, bounds.width, size.width);
        size.width = bounds.width;
    }
    size
}

#[no_mangle]
pub extern "C" fn tdesktop_inline_media_width(
    size: InlineBotLayoutSize,
    cell_height: i32,
    min_width: i32,
) -> i32 {
    scale(size.width, cell_height, size.height).max(min_width)
}

fn fill_axis(main: i32, cross: i32, target: i32, cap: i32) -> (i32, i32) {
    if cap > 0 && main >= cap && cross <= target {
        return (main, cross);
    }
    let scaled = scale(main, target, cross);
    if cap > 0 && cross <= target && scaled > cap {
        (cap, scale(cross, cap, main))
    } else {
        (scaled, target)
    }
}

#[no_mangle]
pub extern "C" fn tdesktop_inline_media_frame(
    size: InlineBotLayoutSize,
    cell: InlineBotLayoutSize,
    max_sticker_size: i32,
) -> InlineBotLayoutSize {
    let (width, height) = if wider_than(&size, &cell) {
        fill_axis(size.width, size.height, cell.height, max_sticker_size)
    } else {
        let (height, width) = fill_axis(size.height, size.width, cell.width, max_sticker_size);
        (width, height)
    };
    InlineBotLayoutSize { width, height }
}

#[no_mangle]
pub extern "C" fn tdesktop_inline_game_frame(
    size: InlineBotLayoutSize,
    mut previous: InlineBotLayoutSize,
    bounds: InlineBotLayoutSize,
) -> InlineBotLayoutSize {
    let resize_by_height = if wider_than(&size, &bounds) {
        size.height >= bounds.height
    } else {
        size.width < bounds.width
    };
    if resize_by_height {
        if size.height > bounds.height {
            previous.width = scale(size.width, bounds.height, size.height);
            previous.height = bounds.height;
        }
    } else if size.width > bounds.width {
        previous.width = bounds.width;
        previous.height = scale(size.height, bounds.width, size.width);
    }
    previous
}

#[repr(C)]
pub struct InlineBotTextRow {
    height: i32,
    description_top: i32,
    description_lines: i32,
    url_top: i32,
}

#[no_mangle]
pub extern "C" fn tdesktop_inline_text_row_height(
    title_height: i32,
    description_height: i32,
    title_line_height: i32,
    body_line_height: i32,
    has_url: i32,
    thumb: i32,
    padding: i32,
) -> InlineBotTextRow {
    let description_lines = if thumb > 0 || has_url != 0 { 2 } else { 3 };
    let title = title_height.min(2 * title_line_height);
    let description = description_height.min(description_lines * body_line_height);
    InlineBotTextRow {
        height: (title + description + has_url * body_line_height).max(thumb) + padding,
        description_top: title,
        description_lines,
        url_top: title + description,
    }
}

const FILE_READY: i64 = 0xfffffff0;
const FILE_LOADED: i64 = 0xfffffff1;
const FILE_FAILED: i64 = 0xfffffff2;

#[repr(i32)]
enum InlineBotFileFormat {
    Unchanged,
    Size,
    DurationAndSize,
    GifAndSize,
    Duration,
    Gif,
    Failed,
    Progress,
    Played,
}

#[repr(C)]
pub struct InlineBotFileStatusInput {
    previous_size: i64,
    offset: i64,
    position: i64,
    length: i64,
    duration_ms: i64,
    frequency: i32,
    failed: u8,
    uploading: u8,
    loading: u8,
    loaded: u8,
    playing: u8,
    show_pause: u8,
    seeking: u8,
}

#[repr(C)]
pub struct InlineBotFileStatus {
    size: i64,
    elapsed: i64,
    duration: i32,
    format: InlineBotFileFormat,
    show_pause: u8,
}

#[no_mangle]
pub unsafe extern "C" fn tdesktop_inline_file_status(
    input: *const InlineBotFileStatusInput,
) -> InlineBotFileStatus {
    use InlineBotFileFormat::*;

    let input = unsafe { &*input };
    let mut size = if input.failed != 0 {
        FILE_FAILED
    } else if input.uploading != 0 || input.loading != 0 {
        input.offset
    } else if input.loaded != 0 {
        FILE_LOADED
    } else {
        FILE_READY
    };
    let mut real_duration = 0;
    if input.playing != 0 && input.frequency != 0 {
        let frequency = i64::from(input.frequency);
        size = (-1i64).wrapping_sub(input.position.wrapping_div(frequency));
        real_duration = input.length.wrapping_div(frequency) as i32;
    }

    let mut result = InlineBotFileStatus {
        size,
        elapsed: 0,
        duration: 0,
        format: Unchanged,
        show_pause: u8::from(input.show_pause != 0 || input.seeking != 0),
    };
    if size == input.previous_size {
        return result;
    }

    let milliseconds = input.duration_ms;
    result.duration = if milliseconds >= 0 {
        (milliseconds / 1000) as i32
    } else {
        -1
    };
    result.format = match size {
        FILE_READY if result.duration >= 0 => DurationAndSize,
        FILE_READY if result.duration < -1 => GifAndSize,
        FILE_LOADED if result.duration >= 0 => Duration,
        FILE_LOADED if result.duration < -1 => Gif,
        FILE_READY | FILE_LOADED => Size,
        FILE_FAILED => Failed,
        0.. => Progress,
        _ => {
            result.elapsed = !size;
            result.duration = real_duration;
            Played
        }
    };
    result
}
