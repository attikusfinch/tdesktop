use std::borrow::Cow;
use std::ffi::c_void;
use std::slice;

#[derive(Clone, Copy)]
#[repr(C)]
pub struct Range {
    available: i32,
    start_line: i32,
    start_column: i32,
    end_line: i32,
    end_column: i32,
    start_offset: i32,
    end_offset: i32,
}

unsafe fn borrowed_slice<'a, T>(ptr: *const T, len: usize) -> &'a [T] {
    if len == 0 {
        &[]
    } else {
        unsafe { slice::from_raw_parts(ptr, len) }
    }
}

type LineOutput = unsafe extern "C" fn(*mut c_void, *const i32, usize);

#[no_mangle]
pub unsafe extern "C" fn tdesktop_iv_markdown_line_starts(
    source: *const u8,
    size: i32,
    context: *mut c_void,
    output: LineOutput,
) {
    let source = unsafe { borrowed_slice(source, size.max(0) as usize) };
    let mut starts = vec![0];
    starts.extend(
        source
            .iter()
            .enumerate()
            .filter_map(|(index, &byte)| (byte == b'\n').then_some((index + 1) as i32)),
    );
    unsafe { output(context, starts.as_ptr(), starts.len()) };
}

fn range_from_columns(
    starts: &[i32],
    size: i32,
    start_line: i32,
    start_column: i32,
    end_line: i32,
    end_column: i32,
) -> Range {
    let mut range = Range {
        available: 0,
        start_line,
        start_column,
        end_line,
        end_column,
        start_offset: 0,
        end_offset: 0,
    };
    let line_start = |line: i32| starts.get((i64::from(line) - 1) as usize);
    if let (Some(&start), Some(&end)) = (line_start(start_line), line_start(end_line)) {
        let limit = i64::from(size.max(0));
        range.available = 1;
        range.start_offset =
            (i64::from(start) + (i64::from(start_column) - 1).max(0)).clamp(0, limit) as i32;
        range.end_offset = (i64::from(end) + i64::from(end_column.max(0))).clamp(0, limit) as i32;
    }
    range
}

fn offset_position(starts: &[i32], offset: i32) -> (i32, i32) {
    let offset = offset.max(0);
    let line = starts.partition_point(|&start| start <= offset);
    if line == 0 {
        (1, offset.saturating_add(1))
    } else {
        (
            line as i32,
            offset.saturating_sub(starts[line - 1]).saturating_add(1),
        )
    }
}

fn range_for_offsets(starts: &[i32], size: i32, start: i32, end: i32) -> Range {
    let (start_line, start_column) = offset_position(starts, start);
    let (end_line, end_column) = offset_position(starts, start.max(end.saturating_sub(1)));
    range_from_columns(starts, size, start_line, start_column, end_line, end_column)
}

#[no_mangle]
pub unsafe extern "C" fn tdesktop_iv_markdown_range_columns(
    starts: *const i32,
    count: usize,
    size: i32,
    start_line: i32,
    start_column: i32,
    end_line: i32,
    end_column: i32,
) -> Range {
    let starts = unsafe { borrowed_slice(starts, count) };
    range_from_columns(starts, size, start_line, start_column, end_line, end_column)
}

#[no_mangle]
pub unsafe extern "C" fn tdesktop_iv_markdown_range_offsets(
    starts: *const i32,
    count: usize,
    size: i32,
    start: i32,
    end: i32,
) -> Range {
    let starts = unsafe { borrowed_slice(starts, count) };
    range_for_offsets(starts, size, start, end)
}

fn parent_block(blocks: &[Range], range: Range) -> usize {
    let position = (range.start_line, range.start_column);
    let mut best = blocks.len();
    let mut best_span = i64::from(i32::MAX);
    for (index, block) in blocks.iter().enumerate() {
        if block.available == 0
            || position < (block.start_line, block.start_column)
            || position > (block.end_line, block.end_column)
        {
            continue;
        }
        let span = (i64::from(block.end_line) - i64::from(block.start_line)) * 1000
            + (i64::from(block.end_column) - i64::from(block.start_column));
        if span < best_span {
            best = index;
            best_span = span;
        }
    }
    best
}

fn looks_like_currency(content: &[u8]) -> bool {
    content.is_empty()
        || (content.iter().any(u8::is_ascii_digit)
            && content
                .iter()
                .all(|byte| matches!(byte, b'0'..=b'9' | b'.' | b',' | b' ')))
}

fn has_strong_math_signal(content: &[u8]) -> bool {
    let visible = |byte: &u8| !matches!(byte, b' ' | b'\t' | b'\n' | b'\r');
    content.iter().enumerate().any(|(index, &byte)| match byte {
        b'\\' => content.get(index + 1).is_some_and(|next| {
            next.is_ascii_alphabetic() || matches!(next, b',' | b':' | b';' | b'!')
        }),
        b'^' | b'_' | b'+' | b'=' | b'<' | b'>' => {
            content[..index].iter().rev().any(visible) && content[index + 1..].iter().any(visible)
        }
        _ => false,
    })
}

fn looks_like_prose(content: &[u8]) -> bool {
    let mut words = 0;
    let mut index = 0;
    while index < content.len() {
        if !content[index].is_ascii_alphabetic() {
            index += 1;
            continue;
        }
        let start = index;
        while index < content.len() && content[index].is_ascii_alphabetic() {
            index += 1;
        }
        let len = index - start;
        if len >= 2 && (start == 0 || content[start - 1] != b'\\') {
            words += 1;
            if words >= 2 || len >= 5 {
                return true;
            }
        }
    }
    false
}

fn strip_blockquote_markers(content: &[u8]) -> Vec<u8> {
    let mut cleaned = Vec::with_capacity(content.len());
    for (index, mut line) in content.split_inclusive(|&byte| byte == b'\n').enumerate() {
        if index != 0 {
            loop {
                let start = line
                    .iter()
                    .take_while(|&&byte| matches!(byte, b' ' | b'\t'))
                    .count();
                line = &line[start..];
                if let Some(rest) = line.strip_prefix(b">") {
                    line = rest;
                } else {
                    break;
                }
            }
        }
        cleaned.extend_from_slice(line);
    }
    cleaned
}

fn closing_delimiter(source: &[u8], mask: &[u8], start: usize, display: bool) -> Option<usize> {
    let mut index = start;
    while index < source.len() {
        if masked(mask, index) {
            index += 1;
            continue;
        }
        match source[index] {
            b'\\' => index += 2,
            b'\n' if !display => break,
            b'$' if !display || unmasked_dollar(source, mask, index + 1) => return Some(index),
            _ => index += 1,
        }
    }
    None
}

fn masked(mask: &[u8], index: usize) -> bool {
    mask.get(index).is_some_and(|&byte| byte != 0)
}

fn unmasked_dollar(source: &[u8], mask: &[u8], index: usize) -> bool {
    source.get(index) == Some(&b'$') && !masked(mask, index)
}

#[repr(i32)]
pub enum ScanError {
    None,
    FormulaTooLarge,
    TooManyFormulas,
}

struct Formula<'a> {
    display: bool,
    content: Cow<'a, [u8]>,
    range: Range,
    parent: usize,
}

type FormulaOutput = unsafe extern "C" fn(*mut c_void, i32, *const u8, usize, *const Range, usize);

// All input slices and callback output are borrowed for the duration of this call.
#[no_mangle]
pub unsafe extern "C" fn tdesktop_iv_markdown_extract_math(
    source: *const u8,
    size: i32,
    mask: *const u8,
    mask_count: usize,
    starts: *const i32,
    line_count: usize,
    blocks: *const Range,
    block_count: usize,
    max_formula_bytes: i32,
    max_formula_count: i32,
    context: *mut c_void,
    output: FormulaOutput,
) -> ScanError {
    let source = unsafe { borrowed_slice(source, size.max(0) as usize) };
    let mask = unsafe { borrowed_slice(mask, mask_count) };
    let starts = unsafe { borrowed_slice(starts, line_count) };
    let blocks = unsafe { borrowed_slice(blocks, block_count) };
    let mut formulas = Vec::new();
    let mut index = 0;
    while index < source.len() {
        if !unmasked_dollar(source, mask, index) || (index > 0 && source[index - 1] == b'\\') {
            index += 1;
            continue;
        }
        let display = unmasked_dollar(source, mask, index + 1);
        let delimiter_size = 1 + display as usize;
        let start = index + delimiter_size;
        let Some(closing) = closing_delimiter(source, mask, start, display) else {
            index += 1;
            continue;
        };
        let content = &source[start..closing];
        let content = if display {
            Cow::Owned(strip_blockquote_markers(content))
        } else {
            if looks_like_currency(content)
                || (!has_strong_math_signal(content) && looks_like_prose(content))
            {
                index += 1;
                continue;
            }
            Cow::Borrowed(content)
        };
        if max_formula_bytes >= 0 && content.len() > max_formula_bytes as usize {
            return ScanError::FormulaTooLarge;
        }
        if max_formula_count >= 0 && formulas.len() >= max_formula_count as usize {
            return ScanError::TooManyFormulas;
        }
        let end = closing + delimiter_size;
        let range = range_for_offsets(starts, size, index as i32, end as i32);
        formulas.push(Formula {
            display,
            content,
            range,
            parent: parent_block(blocks, range),
        });
        index = end;
    }
    for formula in formulas {
        unsafe {
            output(
                context,
                formula.display as i32,
                formula.content.as_ptr(),
                formula.content.len(),
                &formula.range,
                formula.parent,
            )
        };
    }
    ScanError::None
}
