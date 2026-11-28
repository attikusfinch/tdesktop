// This file is part of Telegram Desktop,
// the official desktop application for the Telegram messaging service.
//
// For license and copyright information please follow this link:
// https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL

use std::{collections::HashSet, ffi::c_void, slice};

#[repr(C)]
pub struct Edit {
    begin: usize,
    end: usize,
    tag: u16,
}

#[repr(C)]
pub struct Error {
    name_offset: usize,
    name_size: usize,
}

#[repr(i32)]
pub enum Status {
    Ok = 0,
    ExpectedName = -1,
    ExpectedClose = -2,
    UnknownTag = -3,
    UnexpectedTag = -4,
    RepeatedTag = -5,
}

type Resolve = extern "C-unwind" fn(*mut c_void, *const u8, usize) -> i32;
type Emit = extern "C-unwind" fn(*mut c_void, *const Edit, usize);

fn parse_edits(
    value: &[u8],
    mut resolve: impl FnMut(&[u8]) -> i32,
) -> Result<Vec<Edit>, (Status, Error)> {
    let mut edits = Vec::new();
    let mut used = HashSet::new();
    let mut offset = 0;
    while let Some(next) = value[offset..].iter().position(|&byte| byte == b'{') {
        let begin = offset + next;
        let name_offset = begin + 1;
        let name_size = value[name_offset..]
            .iter()
            .take_while(|&&byte| byte.is_ascii_alphanumeric() || byte == b'_')
            .count();
        let name_end = name_offset + name_size;
        let error = Error {
            name_offset,
            name_size,
        };

        if name_size == 0 {
            return Err((Status::ExpectedName, error));
        }
        if value.get(name_end) != Some(&b'}') {
            return Err((Status::ExpectedClose, error));
        }
        let tag = match resolve(&value[name_offset..name_end]) {
            code if code == Status::UnknownTag as i32 => return Err((Status::UnknownTag, error)),
            code if code == Status::UnexpectedTag as i32 => {
                return Err((Status::UnexpectedTag, error))
            }
            index => index as u16,
        };
        if !used.insert(tag) {
            return Err((Status::RepeatedTag, error));
        }
        offset = name_end + 1;
        edits.push(Edit {
            begin,
            end: offset,
            tag,
        });
    }
    Ok(edits)
}

/// # Safety
/// Nonempty input must remain readable and immutable throughout the call.
/// Callbacks must accept context and may borrow spans only for their call.
/// The error output must be writable and disjoint from the input.
#[no_mangle]
pub unsafe extern "C-unwind" fn td_lang_value_parse(
    data: *const u8,
    size: usize,
    context: *mut c_void,
    resolve: Resolve,
    emit: Emit,
    error: *mut Error,
) -> Status {
    let value = if size == 0 {
        &[]
    } else {
        unsafe { slice::from_raw_parts(data, size) }
    };
    match parse_edits(value, |name| resolve(context, name.as_ptr(), name.len())) {
        Ok(edits) => {
            emit(context, edits.as_ptr(), edits.len());
            Status::Ok
        }
        Err((status, details)) => {
            unsafe { error.write(details) };
            status
        }
    }
}

/// # Safety
/// For nonempty input, data must point to size readable, immutable UTF-16
/// code units for the duration of the call.
#[no_mangle]
pub unsafe extern "C" fn td_lang_value_find_tag(
    data: *const u16,
    size: usize,
    tag: u16,
    command: u16,
    lang_tag_command: u16,
) -> i32 {
    if size < 4 {
        return -1;
    }
    let text = unsafe { slice::from_raw_parts(data, size) };
    let encoded_tag = 0x20 + u32::from(tag);
    let mut offset = 0;
    while offset <= size - 4 {
        if text[offset] == command
            && text[offset + 1] == lang_tag_command
            && text[offset + 3] == command
        {
            if u32::from(text[offset + 2]) == encoded_tag {
                return offset as i32;
            }
            offset += 4;
        } else {
            offset += 1;
        }
    }
    -1
}
