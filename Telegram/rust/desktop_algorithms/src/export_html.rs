mod admin_actions;
mod articles;
mod attribution;
mod bot_permissions;
mod buttons;
mod checklist_actions;
mod contacts;
mod dialog_cards;
mod embeds;
mod galleries;
mod generic_media;
mod gift_actions;
mod gift_offers;
mod giveaways;
mod history_calendar;
mod keyboards;
mod linked_media;
mod list_entries;
mod lists;
mod media;
mod media_entries;
mod membership;
mod message_attribution;
mod message_media;
mod page_navigation;
mod page_shell;
mod paid_posts;
mod personal;
mod polls;
mod profile_media;
mod prose_blocks;
mod quote_details;
mod reactions;
mod references;
mod reply_actions;
mod rich_dates;
mod rich_emoji;
mod rich_figures;
mod rich_leaves;
mod rich_links;
mod service_rows;
mod sessions;
mod tables;
mod text_entities;
mod thumbnails;
mod timed_actions;
mod topic_actions;
mod userpics;
mod wallet_actions;

use std::{borrow::Cow, ffi::c_void, slice};

#[repr(C)]
pub struct Bytes {
    data: *const u8,
    size: usize,
}

impl Bytes {
    unsafe fn read(&self) -> &[u8] {
        unsafe { borrowed(self.data, self.size) }
    }
}

unsafe fn borrowed<'a, T>(data: *const T, size: usize) -> &'a [T] {
    if size == 0 {
        &[]
    } else {
        unsafe { slice::from_raw_parts(data, size) }
    }
}

type Write = unsafe extern "C" fn(*mut c_void, *const u8, usize);

fn replacement(input: &[u8]) -> Option<(&'static [u8], usize)> {
    Some(match input[0] {
        b'\n' => (b"<br>", 1),
        b'"' => (b"&quot;", 1),
        b'&' => (b"&amp;", 1),
        b'\'' => (b"&apos;", 1),
        b'<' => (b"&lt;", 1),
        b'>' => (b"&gt;", 1),
        0xe2 if matches!(input.get(..3), Some([0xe2, 0x80, 0xa8 | 0xa9])) => (b"<br>", 3),
        _ => return None,
    })
}

fn needs_escape(input: &[u8], index: usize) -> bool {
    input[index] < 32 || replacement(&input[index..]).is_some()
}

fn append_escaped(output: &mut Vec<u8>, input: &[u8]) {
    const HEX: &[u8] = b"0123456789ABCDEF";
    let mut cursor = 0;
    while cursor < input.len() {
        let byte = input[cursor];
        if let Some((value, count)) = replacement(&input[cursor..]) {
            output.extend_from_slice(value);
            cursor += count;
        } else {
            if byte < 32 {
                output.extend_from_slice(b"&#x");
                output.push(HEX[(byte >> 4) as usize]);
                output.push(HEX[(byte & 15) as usize]);
                output.push(b';');
            } else {
                output.push(byte);
            }
            cursor += 1;
        }
    }
}

fn escape(input: &[u8]) -> Cow<'_, [u8]> {
    let Some(first) = (0..input.len()).find(|&index| needs_escape(input, index)) else {
        return Cow::Borrowed(input);
    };
    let mut output = Vec::with_capacity(input.len());
    output.extend_from_slice(&input[..first]);
    append_escaped(&mut output, &input[first..]);
    Cow::Owned(output)
}

fn linkify(input: &[u8]) -> Option<Vec<u8>> {
    const DOMAIN: &[u8] = b"https://telegram.org/";
    let mut cursor = 0;
    let mut output = Vec::new();
    while let Some(offset) = input[cursor..]
        .windows(DOMAIN.len())
        .position(|w| w == DOMAIN)
    {
        let start = cursor + offset;
        let tail = start + DOMAIN.len();
        let end = tail
            + input[tail..]
                .iter()
                .take_while(|&&byte| {
                    byte.is_ascii_alphanumeric() || matches!(byte, b'-' | b'_' | b'/')
                })
                .count();
        let link = &input[start..end];
        output.extend_from_slice(&input[cursor..start]);
        output.extend_from_slice(b"<a href=\"");
        output.extend_from_slice(link);
        output.extend_from_slice(b"\">");
        output.extend_from_slice(link);
        output.extend_from_slice(b"</a>");
        cursor = end;
    }
    if cursor == 0 {
        return None;
    }
    output.extend_from_slice(&input[cursor..]);
    Some(output)
}

#[no_mangle]
pub unsafe extern "C" fn tg_export_html_escape(
    value: Bytes,
    with_links: bool,
    context: *mut c_void,
    write: Write,
) {
    let escaped = escape(unsafe { value.read() });
    let linked = if with_links { linkify(&escaped) } else { None };
    let output = linked.as_deref().unwrap_or(&escaped);
    unsafe { write(context, output.as_ptr(), output.len()) };
}

#[cfg(test)]
mod tests {
    use super::linkify;

    #[test]
    fn link_at_start_advances_to_the_trailing_text() {
        assert_eq!(
            linkify(b"https://telegram.org/faq.").as_deref(),
            Some(&b"<a href=\"https://telegram.org/faq\">https://telegram.org/faq</a>."[..]),
        );
    }
}

#[no_mangle]
pub unsafe extern "C" fn tg_export_html_list(
    values: *const Bytes,
    count: usize,
    context: *mut c_void,
    write: Write,
) {
    let values = unsafe { borrowed(values, count) };
    let mut output = Vec::new();
    for (index, value) in values.iter().enumerate() {
        if index > 0 {
            let separator = if index + 1 == count {
                &b" and "[..]
            } else {
                b", "
            };
            output.extend_from_slice(separator);
        }
        output.extend_from_slice(unsafe { value.read() });
    }
    unsafe { write(context, output.as_ptr(), output.len()) };
}

#[repr(C)]
pub struct Attribute {
    name: Bytes,
    value: Bytes,
}

fn append_close_tag(output: &mut Vec<u8>, tag: &[u8], depth: usize) {
    output.push(b'\n');
    output.resize(output.len() + depth, b' ');
    output.extend_from_slice(tag);
}

fn open_div(output: &mut Vec<u8>, class: &[u8], depth: usize) {
    append_open_tag(
        output,
        b"div",
        [(b"class".as_slice(), class)],
        depth,
        true,
        false,
    );
}

fn text_div(output: &mut Vec<u8>, class: &[u8], text: &[u8], depth: usize) {
    open_div(output, class, depth);
    append_escaped(output, text);
    append_close_tag(output, b"</div>\n", depth);
}

fn append_open_tag<'a>(
    output: &mut Vec<u8>,
    name: &[u8],
    attributes: impl IntoIterator<Item = (&'a [u8], &'a [u8])>,
    indent: usize,
    block: bool,
    empty: bool,
) {
    if block {
        output.push(b'\n');
        output.resize(output.len() + indent, b' ');
    }
    output.push(b'<');
    output.extend_from_slice(name);
    for (key, value) in attributes {
        output.push(b' ');
        output.extend_from_slice(key);
        output.extend_from_slice(b"=\"");
        append_escaped(output, value);
        output.push(b'"');
    }
    if empty {
        output.push(b'/');
    }
    output.push(b'>');
    if block {
        output.push(b'\n');
    }
}

#[no_mangle]
pub unsafe extern "C" fn tg_export_html_open_tag(
    name: Bytes,
    attributes: *const Attribute,
    count: usize,
    indent: usize,
    block: bool,
    empty: bool,
    context: *mut c_void,
    write: Write,
) {
    let attributes = unsafe { borrowed(attributes, count) };
    let mut output = Vec::new();
    append_open_tag(
        &mut output,
        unsafe { name.read() },
        attributes
            .iter()
            .map(|attribute| unsafe { (attribute.name.read(), attribute.value.read()) }),
        indent,
        block,
        empty,
    );
    unsafe { write(context, output.as_ptr(), output.len()) };
}
