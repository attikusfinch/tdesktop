/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/

use std::{collections::HashMap, ffi::c_void, ptr, slice};

#[repr(C)]
pub struct PhoneText {
    data: *const u16,
    size: usize,
}

#[repr(C)]
pub struct PhonePattern {
    text: PhoneText,
    classes: *const u8,
}

#[repr(C)]
pub struct PhoneCode {
    code: PhoneText,
    prefixes: *const PhoneText,
    prefix_count: usize,
    patterns: *const PhonePattern,
    pattern_count: usize,
    country_index: usize,
    code_index: usize,
}

const ONLY_GROUPS: u8 = 1;
const SKIP_CODE: u8 = 2;
const INCOMPLETE: u8 = 4;
const ONLY_CODE: u8 = 8;
const DIGIT: u8 = 1;
const SPACE: u8 = 2;
const SLOT: u16 = b'X' as u16;

struct Pattern {
    units: Vec<u16>,
    classes: Vec<u8>,
}

struct Code {
    digits: Vec<u16>,
    prefixes: Vec<Vec<u16>>,
    patterns: Vec<Pattern>,
    country_index: usize,
    code_index: usize,
}

pub struct PhoneData {
    codes: Vec<Code>,
    by_code: HashMap<Vec<u16>, usize>,
    max_code_size: usize,
}

type PhoneResult =
    extern "C-unwind" fn(*mut c_void, usize, usize, *const u16, usize, *const i32, usize);

unsafe fn view<'a, T>(data: *const T, size: usize) -> &'a [T] {
    if size == 0 {
        &[]
    } else {
        unsafe { slice::from_raw_parts(data, size) }
    }
}

// All views are borrowed during construction. The snapshot owns its UTF-16
// data and the character classes supplied by Qt.
#[no_mangle]
pub unsafe extern "C" fn td_country_phones_create(
    codes: *const PhoneCode,
    count: usize,
) -> *const PhoneData {
    let mut data = PhoneData {
        codes: Vec::with_capacity(count),
        by_code: HashMap::with_capacity(count),
        max_code_size: 0,
    };
    for entry in unsafe { view(codes, count) } {
        let digits = unsafe { view(entry.code.data, entry.code.size) }.to_vec();
        data.max_code_size = data.max_code_size.max(digits.len());
        // QHash::insert replaces the earlier country for a shared code.
        data.by_code.insert(digits.clone(), entry.country_index);
        data.codes.push(Code {
            digits,
            prefixes: unsafe { view(entry.prefixes, entry.prefix_count) }
                .iter()
                .map(|prefix| unsafe { view(prefix.data, prefix.size) }.to_vec())
                .collect(),
            patterns: unsafe { view(entry.patterns, entry.pattern_count) }
                .iter()
                .map(|pattern| Pattern {
                    units: unsafe { view(pattern.text.data, pattern.text.size) }.to_vec(),
                    classes: unsafe { view(pattern.classes, pattern.text.size) }.to_vec(),
                })
                .collect(),
            country_index: entry.country_index,
            code_index: entry.code_index,
        });
    }
    Box::into_raw(Box::new(data))
}

#[no_mangle]
pub unsafe extern "C" fn td_country_phones_destroy(data: *const PhoneData) {
    drop(unsafe { Box::from_raw(data.cast_mut()) });
}

#[no_mangle]
pub unsafe extern "C" fn td_country_phones_lookup(
    data: *const PhoneData,
    phone: PhoneText,
    allow_empty: u8,
    code_size: *mut usize,
) -> usize {
    let data = unsafe { &*data };
    let phone = unsafe { view(phone.data, phone.size) };
    let first = if allow_empty == 0 { 1 } else { 0 };
    for len in (first..=phone.len().min(data.max_code_size)).rev() {
        if let Some(&country) = data.by_code.get(&phone[..len]) {
            unsafe { *code_size = len };
            return country;
        }
    }
    usize::MAX
}

impl PhoneData {
    fn select(&self, phone: &[u16]) -> Option<&Code> {
        let mut best = None;
        let mut best_size = 0;
        for code in &self.codes {
            let Some(tail) = phone.strip_prefix(code.digits.as_slice()) else {
                continue;
            };
            for prefix in &code.prefixes {
                let size = code.digits.len() + prefix.len();
                if size > best_size && tail.starts_with(prefix) {
                    best = Some(code);
                    best_size = size;
                }
            }
        }
        best
    }
}

fn incomplete_groups(code: &Code, tail: &[u16], skip_code: bool) -> Vec<i32> {
    let initial = if skip_code {
        Vec::new()
    } else {
        vec![code.digits.len() as i32]
    };
    let mut best = initial.clone();
    let mut best_score = -1;
    for pattern in &code.patterns {
        let mut groups = initial.clone();
        let mut group_size = 0;
        let mut offset = 0;
        let mut score = 0;
        let mut failed = false;
        for (&unit, &class) in pattern.units.iter().zip(&pattern.classes) {
            if class == DIGIT {
                if tail.get(offset) == Some(&unit) {
                    score += 1;
                } else {
                    failed = true;
                }
            }
            if class == SPACE {
                groups.push(group_size);
                group_size = 0;
            } else {
                group_size += 1;
                offset += 1;
            }
        }
        // A partial match can supply groups while leaving the score open
        // for the next pattern, as in the original incomplete-input path.
        if score > best_score {
            best_score = if failed { -1 } else { score };
            if group_size != 0 {
                groups.push(group_size);
            }
            best = groups;
        }
    }
    best
}

#[derive(Default)]
struct Formatted {
    text: Vec<u16>,
    groups: Vec<i32>,
}

fn apply_pattern(pattern: &Pattern, tail: &[u16], only_groups: bool) -> Option<(usize, Formatted)> {
    let mut result = Formatted::default();
    let mut pattern = pattern
        .units
        .iter()
        .copied()
        .zip(pattern.classes.iter().copied())
        .peekable();
    let mut score = 0;
    let mut group_size = 0;
    for &unit in tail {
        while let Some(&(token, class)) = pattern.peek() {
            if token == SLOT || class == DIGIT {
                break;
            }
            pattern.next();
            if only_groups {
                result.groups.push(group_size);
                group_size = 0;
            } else {
                result.text.push(token);
            }
        }
        if let Some((token, _)) = pattern.next() {
            if token != SLOT {
                if token != unit {
                    return None;
                }
                score += 1;
            }
        }
        if only_groups {
            group_size += 1;
        } else {
            result.text.push(unit);
        }
    }
    if group_size != 0 {
        result.groups.push(group_size);
    }
    Some((score, result))
}

// The callback is synchronous. Its buffers are valid only during the call.
// A null text pointer requests the original suffix for a formatting result.
#[no_mangle]
pub unsafe extern "C-unwind" fn td_country_phones_format(
    data: *const PhoneData,
    phone: PhoneText,
    flags: u8,
    context: *mut c_void,
    callback: PhoneResult,
) {
    let phone = unsafe { view(phone.data, phone.size) };
    if phone.is_empty() {
        return;
    }
    let Some(code) = (unsafe { &*data }).select(phone) else {
        return;
    };
    let mut result = Formatted::default();
    let mut use_text = false;
    if flags & ONLY_CODE == 0 {
        let tail = &phone[code.digits.len()..];
        let only_groups = flags & ONLY_GROUPS != 0;
        let skip_code = flags & SKIP_CODE != 0;
        if only_groups && flags & INCOMPLETE != 0 {
            result.groups = incomplete_groups(code, tail, skip_code);
        } else {
            let mut matched = false;
            let mut best_score = 0;
            for pattern in &code.patterns {
                if let Some((score, candidate)) = apply_pattern(pattern, tail, only_groups) {
                    if score >= best_score {
                        best_score = score;
                        result = candidate;
                        matched = true;
                    }
                }
            }
            if only_groups {
                if !skip_code {
                    result.groups.insert(0, code.digits.len() as i32);
                }
            } else if !skip_code {
                let mut text = Vec::new();
                text.push(b'+' as u16);
                text.extend_from_slice(&code.digits);
                text.push(b' ' as u16);
                text.extend_from_slice(if matched { &result.text } else { tail });
                result.text = text;
                use_text = true;
            } else if matched {
                use_text = true;
            }
        }
    }
    // An empty successful match needs a non-null marker so the caller can
    // distinguish it from the unformatted suffix.
    static EMPTY_TEXT: u16 = 0;
    let text = match (use_text, result.text.is_empty()) {
        (false, _) => ptr::null(),
        (true, true) => &EMPTY_TEXT,
        (true, false) => result.text.as_ptr(),
    };
    callback(
        context,
        code.country_index,
        code.code_index,
        text,
        result.text.len(),
        result.groups.as_ptr(),
        result.groups.len(),
    );
}
