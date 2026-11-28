use std::{ffi::c_void, slice};

const LETTER: u8 = 1;
const WORD: u8 = 2;
const SPACE: u8 = 4;
const LINK_END: u8 = 8;
const ALMOST_LINK_END: u8 = 16;
const SENDABLE: u8 = 32;

type Classify = extern "C-unwind" fn(u16) -> u8;

#[repr(C)]
#[derive(Clone, Copy)]
pub struct Span {
    start: i32,
    length: i32,
}

impl Span {
    fn end(self) -> i32 {
        self.start + self.length
    }
}

#[repr(C)]
pub struct Domain {
    start: i32,
    end: i32,
    valid: bool,
    email: bool,
}

#[repr(C)]
pub struct Tag {
    span: Span,
    transparent: bool,
}

// Each caller lends its QString storage (or the fragment prefix) for this call.
unsafe fn units<'a>(text: *const u16, size: i32) -> &'a [u16] {
    unsafe { slice::from_raw_parts(text, size as usize) }
}

#[no_mangle]
pub unsafe extern "C-unwind" fn td_message_field_inline(
    text: *const u16,
    size: i32,
    first_tag: i32,
    classify: Classify,
) -> Span {
    let text = unsafe { units(text, size) };
    let invalid = Span {
        start: 0,
        length: 0,
    };
    if size <= 2 || text[0] != b'@' as u16 || classify(text[1]) & LETTER == 0 {
        return invalid;
    }
    let end = text[2..]
        .iter()
        .position(|&ch| classify(ch) & WORD == 0)
        .map_or(text.len(), |i| i + 2);
    let valid = if end == text.len() {
        text.ends_with(&[b'b' as u16, b'o' as u16, b't' as u16])
    } else {
        classify(text[end]) & SPACE != 0
    };
    if !valid || first_tag < end as i32 {
        return invalid;
    }
    Span {
        start: 1,
        length: end as i32 - 1,
    }
}

#[no_mangle]
pub unsafe extern "C-unwind" fn td_message_field_autocomplete(
    text: *const u16,
    cursor: i32,
    at_start: bool,
    mentions: bool,
    hashtags: bool,
    commands: bool,
    classify: Classify,
) -> i32 {
    let text = unsafe { units(text, cursor) };
    let mut i = text.len();
    let mut mention_in_command = false;
    while i != 0 {
        i -= 1;
        let ch = text[i];
        match ch {
            64 if mentions => {
                let next_valid = i + 1 == text.len()
                    || classify(text[i + 1]) & (LETTER | WORD) != 0 && text[i + 1] != b'_' as u16;
                let preceded_by_word = i > 0 && classify(text[i - 1]) & WORD != 0;
                if next_valid && !preceded_by_word {
                    return i as i32;
                }
                if next_valid && preceded_by_word && i > 1 && !mention_in_command {
                    mention_in_command = true;
                    i -= 1;
                    continue;
                }
                break;
            }
            35 if hashtags && (i == 0 || classify(text[i - 1]) & WORD == 0) => return i as i32,
            47 if commands && i == 0 && at_start => return 0,
            64 | 35 | 47 => break,
            _ => {}
        }
        let distance = text.len() - i - 1;
        if distance > 127 || (!mention_in_command && distance > 63) || classify(ch) & WORD == 0 {
            break;
        }
    }
    -1
}

#[no_mangle]
pub unsafe extern "C-unwind" fn td_message_field_has_send_text(
    text: *const u16,
    size: i32,
    classify: Classify,
) -> bool {
    unsafe { units(text, size) }
        .iter()
        .any(|&ch| classify(ch) & SENDABLE != 0)
}

#[no_mangle]
pub unsafe extern "C" fn td_message_field_prevent_inline(text: *const u16, size: i32) -> bool {
    unsafe { units(text, size) }
        .iter()
        .copied()
        .find(|&ch| ch != 0xfffc)
        == Some(b'@' as u16)
}

#[no_mangle]
pub extern "C" fn td_message_field_link_delay(length: i32, last_length: i32) -> i32 {
    if length.abs_diff(last_length) > 2 {
        0
    } else {
        1000
    }
}

fn link_end(text: &[u16], mut pos: usize, classify: Classify) -> usize {
    let mut brackets = Vec::new();
    while pos < text.len() {
        let flags = classify(text[pos]);
        if flags & LINK_END != 0 {
            break;
        }
        if flags & ALMOST_LINK_END != 0 {
            let mut next = pos + 1;
            while next < text.len() && classify(text[next]) & ALMOST_LINK_END != 0 {
                next += 1;
            }
            if next == text.len() || classify(text[next]) & LINK_END != 0 {
                break;
            }
            pos = next;
        }
        match text[pos] {
            40 | 91 | 123 | 60 => brackets.push(pos),
            41 | 93 | 125 | 62 => {
                let Some(open) = brackets.pop() else { break };
                if !matches!(
                    (text[open], text[pos]),
                    (40, 41) | (91, 93) | (123, 125) | (60, 62)
                ) {
                    return open;
                }
            }
            _ => {}
        }
        pos += 1;
    }
    pos
}

type FindDomain = extern "C-unwind" fn(*mut c_void, i32, i32) -> Domain;
type ReadTag = extern "C-unwind" fn(*mut c_void, i32) -> Tag;
type EmitLink = extern "C-unwind" fn(*mut c_void, Span, i32);

#[no_mangle]
pub unsafe extern "C-unwind" fn td_message_field_links(
    text: *const u16,
    size: i32,
    context: *mut c_void,
    tags: i32,
    markdown_tags: i32,
    final_offset: i32,
    classify: Classify,
    find_domain: FindDomain,
    read_tag: ReadTag,
    read_markdown: ReadTag,
    emit: EmitLink,
) {
    let text = unsafe { units(text, size) };
    let mut tag = 0;
    let mut markdown = 0;
    let mut offset = 0;
    let mut match_offset = 0;
    let process_before = |tag: &mut i32, offset| {
        while *tag < tags {
            let next = read_tag(context, *tag);
            if next.span.end() > offset && !next.transparent {
                break;
            }
            emit(context, next.span, *tag);
            *tag += 1;
        }
    };
    while offset < size {
        let domain = find_domain(context, offset, match_offset);
        if domain.start < 0 {
            break;
        }
        if domain.email || !domain.valid {
            offset = domain.end;
            match_offset = offset;
            continue;
        }
        let end = link_end(text, domain.end as usize, classify) as i32;
        if end > domain.end && !matches!(text[domain.end as usize], 47 | 63) {
            match_offset = domain.end;
            continue;
        }
        let range = Span {
            start: domain.start,
            length: end - domain.start,
        };
        process_before(&mut tag, range.start);
        let previous_tag = tag;
        while tag < tags {
            let next = read_tag(context, tag);
            if next.span.start >= end {
                break;
            }
            emit(context, next.span, tag);
            tag += 1;
        }
        if tag == previous_tag {
            let mut allowed = true;
            while markdown < markdown_tags {
                let next = read_markdown(context, markdown);
                if next.transparent || next.span.end() <= range.start {
                    markdown += 1;
                    continue;
                }
                // Only a closed, non-formatting tag covering the whole URL blocks it.
                allowed = next.span.start >= end
                    || next.span.start > range.start
                    || next.span.end() < end;
                break;
            }
            if allowed {
                emit(context, range, -1);
            }
        }
        offset = end;
        match_offset = end;
    }
    process_before(&mut tag, final_offset);
}

#[no_mangle]
pub extern "C-unwind" fn td_message_field_links_changed(
    count: i32,
    current_count: i32,
    context: *mut c_void,
    equal: extern "C-unwind" fn(*mut c_void, i32) -> bool,
) -> bool {
    count != current_count || (0..count).any(|index| !equal(context, index))
}

#[no_mangle]
pub extern "C-unwind" fn td_message_field_edit_offset(
    size: i32,
    requested: i32,
    is_end: bool,
    context: *mut c_void,
    emoji_length: extern "C-unwind" fn(*mut c_void, i32) -> i32,
) -> i32 {
    let offset = requested.min(size);
    let mut result = 0;
    let mut pos = 0;
    while pos < offset {
        let emoji = emoji_length(context, pos);
        let length = if emoji == 0 { 1 } else { emoji };
        if pos + length > offset {
            return result + i32::from(is_end);
        }
        result += 1;
        pos += length;
    }
    result + offset - pos
}
