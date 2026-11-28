// This file is part of Telegram Desktop.
//
// For license and copyright information please follow this link:
// https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL

use std::{collections::HashMap, ffi::c_void, slice};

#[repr(u8)]
#[derive(Clone, Copy)]
pub enum Event {
    Pair,
    Alias,
    Color,
    InvalidColor,
    TooLarge,
    MissingName,
    UnexpectedEnd,
    MissingColon,
    MissingValue,
    MissingSemicolon,
}

#[repr(u8)]
#[derive(PartialEq)]
pub enum Action {
    Continue,
    Stop,
    UnknownKey,
}

type Callback = extern "C-unwind" fn(
    *mut c_void,
    Event,
    *const u8,
    usize,
    *const u8,
    usize,
    *const u8,
) -> Action;

fn strip_comments(input: &[u8]) -> Vec<u8> {
    #[derive(PartialEq)]
    enum Comment {
        None,
        Line,
        Block,
    }

    let mut result = Vec::new();
    let mut comment = Comment::None;
    let mut inside_string = false;
    let mut offset = 0;
    let mut index = 0;
    while index < input.len() {
        let byte = input[index];
        let next = input.get(index + 1).copied();
        // Match stripComments: a quote is escaped by one preceding backslash,
        // including its two-byte lookbehind rule for consecutive backslashes.
        if comment == Comment::None
            && byte == b'"'
            && !(index > 0 && input[index - 1] == b'\\' && (index < 2 || input[index - 2] != b'\\'))
        {
            inside_string = !inside_string;
        }
        if inside_string {
            index += 1;
            continue;
        }
        let newline = match (byte, next) {
            (b'\r', Some(b'\n')) => 2,
            (b'\n', _) => 1,
            _ => 0,
        };
        match (&comment, byte, next) {
            (Comment::None, b'/', Some(marker @ (b'/' | b'*'))) => {
                result.extend_from_slice(&input[offset..index]);
                offset = index;
                index += 2;
                comment = if marker == b'/' {
                    Comment::Line
                } else {
                    Comment::Block
                };
            }
            (Comment::Block, b'*', Some(b'/')) => {
                index += 2;
                result.push(b' ');
                offset = index;
                comment = Comment::None;
            }
            (Comment::Line | Comment::Block, _, _) if newline != 0 => {
                if index > offset {
                    result.push(b' ');
                }
                offset = index;
                index += newline;
                if comment == Comment::Line {
                    comment = Comment::None;
                } else {
                    result.extend_from_slice(&input[offset..index]);
                    offset = index;
                }
            }
            _ => index += 1,
        }
    }
    if comment == Comment::None {
        result.extend_from_slice(&input[offset..]);
    }
    result
}

fn skip_whitespace(input: &mut &[u8]) {
    let size = input
        .iter()
        .take_while(|&&byte| matches!(byte, b' ' | b'\n' | b'\t' | b'\r'))
        .count();
    *input = &input[size..];
}

fn take_name<'a>(input: &mut &'a [u8]) -> &'a [u8] {
    let size = input
        .iter()
        .take_while(|&&byte| byte.is_ascii_alphanumeric() || byte == b'_')
        .count();
    let (name, rest) = input.split_at(size);
    *input = rest;
    name
}

fn delimiter(input: &mut &[u8], expected: u8, mismatch: Event) -> Result<(), Event> {
    skip_whitespace(input);
    match input.split_first() {
        Some((&byte, rest)) if byte == expected => {
            *input = rest;
            Ok(())
        }
        Some(_) => Err(mismatch),
        None => Err(Event::UnexpectedEnd),
    }
}

fn read_value<'a>(input: &mut &'a [u8]) -> Result<&'a [u8], Event> {
    delimiter(input, b':', Event::MissingColon)?;
    skip_whitespace(input);
    let start = *input;
    if start.is_empty() {
        return Err(Event::UnexpectedEnd);
    }
    if let Some(rest) = input.strip_prefix(b"#") {
        *input = rest;
    }
    if take_name(input).is_empty() {
        return Err(Event::MissingValue);
    }
    let value = &start[..start.len() - input.len()];
    delimiter(input, b';', Event::MissingSemicolon)?;
    Ok(value)
}

fn color_value(value: &[u8], rgba: &mut [u8; 4]) -> Event {
    if value[0] != b'#' || !matches!(value.len(), 7 | 9) {
        return Event::Alias;
    }
    let mut valid = true;
    let mut digit = |byte| match byte {
        b'0'..=b'9' => byte - b'0',
        b'a'..=b'f' => byte - b'a' + 10,
        b'A'..=b'F' => byte - b'A' + 10,
        _ => {
            valid = false;
            15
        }
    };
    for (channel, pair) in rgba.iter_mut().zip(value[1..].chunks_exact(2)) {
        *channel = (digit(pair[0]) << 4) | digit(pair[1]);
    }
    if valid {
        Event::Color
    } else {
        // Qt still runs the colorizer with these channels before warning.
        Event::InvalidColor
    }
}

#[no_mangle]
pub unsafe extern "C-unwind" fn td_theme_palette_read(
    data: *const u8,
    size: usize,
    limit: usize,
    resolve: bool,
    context: *mut c_void,
    callback: Callback,
) -> bool {
    let emit = |event, name: &[u8], value: &[u8], rgba: &[u8; 4]| {
        callback(
            context,
            event,
            name.as_ptr(),
            name.len(),
            value.as_ptr(),
            value.len(),
            rgba.as_ptr(),
        )
    };
    if size > limit {
        emit(Event::TooLarge, &[], &[], &[0; 4]);
        return false;
    }
    let bytes = if size == 0 {
        Vec::new()
    } else {
        // Each callback borrows spans from this owned buffer.
        strip_comments(unsafe { slice::from_raw_parts(data, size) })
    };
    let mut input = bytes.as_slice();
    let mut unsupported = HashMap::new();
    loop {
        skip_whitespace(&mut input);
        if input.is_empty() {
            return true;
        }
        let name = take_name(&mut input);
        if name.is_empty() {
            emit(Event::MissingName, name, &[], &[0; 4]);
            return false;
        }
        let value = match read_value(&mut input) {
            Ok(value) => value,
            Err(event) => {
                emit(event, name, &[], &[0; 4]);
                return false;
            }
        };
        let mut rgba = [255; 4];
        let (event, value) = if resolve {
            let value = unsupported.get(value).copied().unwrap_or(value);
            (color_value(value, &mut rgba), value)
        } else {
            (Event::Pair, value)
        };
        match emit(event, name, value, &rgba) {
            Action::Stop => return false,
            Action::UnknownKey if matches!(event, Event::Alias | Event::Color) => {
                unsupported.insert(name, value);
            }
            _ => {}
        }
    }
}
