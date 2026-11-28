// This file is part of Telegram Desktop.
//
// For license and copyright information please follow this link:
// https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL

use std::{ffi::c_void, ops::Range, slice};

#[repr(u8)]
pub enum Status {
    Ok = 0,
    Empty = 1,
    BeforeKey = 2,
    AfterKey = 3,
    EndOfFile = 4,
    Equals = 5,
    BeforeValue = 6,
    EndOfString = 7,
    Semicolon = 8,
}

#[repr(C)]
pub struct Error {
    // Offsets into the normalized, comment-stripped bytes.
    position: usize,
    key_offset: usize,
    key_size: usize,
}

struct Scanner<'a> {
    bytes: &'a [u8],
    position: usize,
}

impl Scanner<'_> {
    fn peek(&self) -> Option<u8> {
        self.bytes.get(self.position).copied()
    }

    fn skip_whitespace(&mut self) {
        while matches!(self.peek(), Some(b' ' | b'\n' | b'\t' | b'\r')) {
            self.position += 1;
        }
    }

    fn delimiter(&mut self, expected: u8, mismatch: Status) -> Result<(), Status> {
        self.skip_whitespace();
        match self.peek() {
            Some(byte) if byte == expected => {
                self.position += 1;
                Ok(())
            }
            Some(_) => Err(mismatch),
            None => Err(Status::EndOfFile),
        }
    }

    fn key(&mut self, key: &mut Range<usize>) -> Result<(), Status> {
        if self.peek() != Some(b'"') {
            return Err(Status::BeforeKey);
        }
        self.position += 1;
        key.start = self.position;
        while matches!(
            self.peek(),
            Some(b'a'..=b'z' | b'A'..=b'Z' | b'0'..=b'9' | b'_' | b'#')
        ) {
            self.position += 1;
        }
        key.end = self.position;
        if self.peek() != Some(b'"') {
            return Err(Status::AfterKey);
        }
        self.position += 1;
        self.delimiter(b'=', Status::Equals)?;
        self.delimiter(b'"', Status::BeforeValue)
    }

    fn value(&mut self, mut decoded: Option<&mut Vec<u8>>) -> Result<(), Status> {
        let mut start = self.position;
        loop {
            match self.peek() {
                Some(b'"') => break,
                Some(b'\n') => return Err(Status::EndOfString),
                Some(b'\\') => match self.bytes.get(self.position + 1).copied() {
                    Some(escaped @ (b'"' | b'\\' | b'n')) => {
                        if let Some(output) = decoded.as_deref_mut() {
                            output.extend_from_slice(&self.bytes[start..self.position]);
                            output.push(if escaped == b'n' { b'\n' } else { escaped });
                        }
                        self.position += 2;
                        start = self.position;
                        continue;
                    }
                    Some(_) => {}
                    None => return Err(Status::EndOfFile),
                },
                Some(_) => {}
                None => return Err(Status::EndOfFile),
            }
            self.position += 1;
        }
        if let Some(output) = decoded {
            output.extend_from_slice(&self.bytes[start..self.position]);
        }
        self.position += 1;
        self.delimiter(b';', Status::Semicolon)
    }
}

type Select = extern "C-unwind" fn(*mut c_void, *const u8, usize) -> i32;
type Emit = extern "C-unwind" fn(*mut c_void, *const u8, usize, i32, *const u8, usize);

/// # Safety
/// For nonempty input, data must point to size readable bytes throughout the
/// call. error must be writable and disjoint from that input. The callbacks
/// must accept context and may borrow the passed spans only during their call.
#[no_mangle]
pub unsafe extern "C-unwind" fn td_lang_file_parser_parse(
    data: *const u8,
    size: usize,
    context: *mut c_void,
    select: Select,
    emit: Emit,
    error: *mut Error,
) -> Status {
    let mut key = 0..0;
    let mut scanner = Scanner {
        bytes: if size == 0 {
            &[]
        } else {
            unsafe { slice::from_raw_parts(data, size) }
        },
        position: 0,
    };
    let status = if size == 0 {
        Status::Empty
    } else {
        let mut decoded = Vec::new();
        loop {
            scanner.skip_whitespace();
            if scanner.peek().is_none() {
                return Status::Ok;
            }
            key = scanner.position..scanner.position;
            if let Err(status) = scanner.key(&mut key) {
                break status;
            }
            let name = &scanner.bytes[key.clone()];
            let index = select(context, name.as_ptr(), name.len());
            decoded.clear();
            if let Err(status) = scanner.value((index >= 0).then_some(&mut decoded)) {
                break status;
            }
            if index >= 0 {
                emit(
                    context,
                    name.as_ptr(),
                    name.len(),
                    index,
                    decoded.as_ptr(),
                    decoded.len(),
                );
            }
        }
    };
    unsafe {
        error.write(Error {
            position: scanner.position,
            key_offset: key.start,
            key_size: key.len(),
        });
    }
    status
}
