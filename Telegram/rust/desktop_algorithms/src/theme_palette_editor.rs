// This file is part of Telegram Desktop.
//
// For license and copyright information please follow this link:
// https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL

use std::{collections::HashSet, ffi::c_void, ops::Range, slice};

type Emit = extern "C-unwind" fn(*mut c_void, *const u8, usize);
type Colorize = extern "C-unwind" fn(*const c_void, *const u8, usize, *mut u8);

fn skip_whitespace_and_comments(input: &mut &[u8]) {
    loop {
        let spaces = input
            .iter()
            .take_while(|&&byte| matches!(byte, b' ' | b'\n' | b'\t' | b'\r'))
            .count();
        *input = &input[spaces..];
        if let Some(comment) = input.strip_prefix(b"//") {
            let end = comment
                .iter()
                .position(|&byte| byte == b'\n')
                .unwrap_or(comment.len());
            *input = &comment[end..];
        } else if let Some(comment) = input.strip_prefix(b"/*") {
            let end = comment
                .windows(2)
                .position(|pair| pair == b"*/")
                .map_or(comment.len(), |offset| offset + 2);
            *input = &comment[end..];
        } else {
            return;
        }
    }
}

fn take_name(input: &mut &[u8]) {
    let size = input
        .iter()
        .take_while(|&&byte| byte.is_ascii_alphanumeric() || byte == b'_')
        .count();
    *input = &input[size..];
}

fn take_delimiter(input: &mut &[u8], delimiter: u8) -> Option<()> {
    skip_whitespace_and_comments(input);
    *input = input.strip_prefix(&[delimiter])?;
    Some(())
}

fn next_value(content: &[u8], offset: usize) -> Option<Option<(Range<usize>, Range<usize>)>> {
    let mut input = &content[offset..];
    skip_whitespace_and_comments(&mut input);
    if input.is_empty() {
        return Some(None);
    }
    let name_start = content.len() - input.len();
    take_name(&mut input);
    let name_end = content.len() - input.len();
    take_delimiter(&mut input, b':')?;
    skip_whitespace_and_comments(&mut input);
    let value_start = content.len() - input.len();
    if let Some(rest) = input.strip_prefix(b"#") {
        input = rest;
    }
    take_name(&mut input);
    let value_end = content.len() - input.len();
    if value_start == value_end {
        return None;
    }
    Some(Some((name_start..name_end, value_start..value_end)))
}

fn after_semicolon(content: &[u8], offset: usize) -> Option<usize> {
    let mut input = &content[offset..];
    take_delimiter(&mut input, b';')?;
    Some(content.len() - input.len())
}

fn read_color(hex: &[u8]) -> Option<[u8; 4]> {
    if !matches!(hex.len(), 6 | 8) {
        return None;
    }
    let mut rgba = [255; 4];
    let digit = |byte: u8| match byte {
        b'0'..=b'9' => Some(byte - b'0'),
        b'a'..=b'f' => Some(byte - b'a' + 10),
        b'A'..=b'F' => Some(byte - b'A' + 10),
        _ => None,
    };
    for (channel, pair) in rgba.iter_mut().zip(hex.chunks_exact(2)) {
        *channel = (digit(pair[0])? << 4) | digit(pair[1])?;
    }
    Some(rgba)
}

fn is_color(value: &[u8]) -> bool {
    value.strip_prefix(b"#").and_then(read_color).is_some()
}

fn replace(content: &[u8], name: &[u8], replacement: &[u8]) -> Option<Vec<u8>> {
    let mut valid_names = HashSet::new();
    let mut last_value = None;
    let mut offset = 0;
    while let Some((found_name, value)) = next_value(content, offset)? {
        let found_name = &content[found_name];
        let bytes = &content[value.clone()];
        let end = value.end;
        if valid_names.contains(bytes) || is_color(bytes) {
            valid_names.insert(found_name);
            if found_name == name {
                last_value = Some(value);
            }
        }
        offset = after_semicolon(content, end)?;
    }
    let mut result = Vec::new();
    if let Some(value) = last_value {
        result.extend_from_slice(&content[..value.start]);
        result.extend_from_slice(replacement);
        result.extend_from_slice(&content[value.end..]);
    } else {
        let newline: &[u8] = if content.windows(2).any(|pair| pair == b"\r\n") {
            b"\r\n"
        } else {
            b"\n"
        };
        result.extend_from_slice(content);
        if !content.ends_with(b"\n") {
            result.extend_from_slice(newline);
        }
        result.extend_from_slice(name);
        result.extend_from_slice(b": ");
        result.extend_from_slice(replacement);
        result.extend_from_slice(b";");
        result.extend_from_slice(newline);
    }
    Some(result)
}

fn colorize_content(content: &mut [u8], mut colorize: impl FnMut(&[u8], &mut [u8])) -> Option<()> {
    let mut offset = 0;
    while let Some((_, value)) = next_value(content, offset)? {
        let end = value.end;
        if is_color(&content[value.clone()]) {
            let mut output = [0; 9];
            let output = &mut output[..value.len()];
            colorize(&content[value.clone()], output);
            content[value].copy_from_slice(output);
        }
        // The editor calls the colorizer even when this delimiter is missing.
        offset = after_semicolon(content, end)?;
    }
    Some(())
}

unsafe fn bytes<'a>(data: *const u8, size: usize) -> &'a [u8] {
    if size == 0 {
        &[]
    } else {
        unsafe { slice::from_raw_parts(data, size) }
    }
}

#[no_mangle]
pub unsafe extern "C-unwind" fn td_theme_palette_editor_replace(
    content: *const u8,
    size: usize,
    name: *const u8,
    name_size: usize,
    value: *const u8,
    value_size: usize,
    context: *mut c_void,
    emit: Emit,
) -> bool {
    let result = unsafe {
        replace(
            bytes(content, size),
            bytes(name, name_size),
            bytes(value, value_size),
        )
    };
    if let Some(result) = result {
        emit(context, result.as_ptr(), result.len());
        true
    } else {
        false
    }
}

#[no_mangle]
pub unsafe extern "C-unwind" fn td_theme_palette_editor_colorize(
    content: *mut u8,
    size: usize,
    context: *const c_void,
    colorize: Colorize,
) -> bool {
    if size == 0 {
        return true;
    }
    let content = unsafe { slice::from_raw_parts_mut(content, size) };
    colorize_content(content, |value, output| {
        colorize(context, value.as_ptr(), value.len(), output.as_mut_ptr());
    })
    .is_some()
}

#[no_mangle]
pub unsafe extern "C" fn td_theme_palette_editor_read_color(
    data: *const u8,
    size: usize,
    rgba: *mut u8,
) -> bool {
    if let Some(color) = read_color(unsafe { bytes(data, size) }) {
        unsafe { rgba.copy_from_nonoverlapping(color.as_ptr(), color.len()) };
        true
    } else {
        false
    }
}

#[no_mangle]
pub unsafe extern "C" fn td_theme_palette_editor_write_color(
    rgba: *const u8,
    output: *mut u8,
) -> usize {
    let rgba = unsafe { slice::from_raw_parts(rgba, 4) };
    let size = if rgba[3] == 255 { 7 } else { 9 };
    let output = unsafe { slice::from_raw_parts_mut(output, size) };
    let digits = b"0123456789abcdef";
    output[0] = b'#';
    for (&channel, pair) in rgba.iter().zip(output[1..].chunks_exact_mut(2)) {
        pair[0] = digits[usize::from(channel >> 4)];
        pair[1] = digits[usize::from(channel & 15)];
    }
    size
}
