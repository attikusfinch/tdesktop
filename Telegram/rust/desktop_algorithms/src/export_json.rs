mod action_fields;
mod articles;
mod block_wrappers;
mod bot_permissions;
mod buttons;
mod call_actions;
mod contacts;
mod dialog_headers;
mod documents;
mod embeds;
mod galleries;
mod giveaways;
mod keyboards;
mod lists;
mod media_blocks;
mod membership;
mod message_headers;
mod message_media;
mod origins;
mod other_data;
mod payment_actions;
mod peer_actions;
mod personal;
mod poll_todos;
mod prose_blocks;
mod reactions;
mod references;
mod reply_actions;
mod section_envelopes;
mod sessions;
mod star_gifts;
mod story_slices;
mod tables;
mod topic_actions;
mod wallet_actions;

use std::ffi::c_void;
use std::slice;

#[repr(C)]
#[derive(Clone, Copy)]
pub struct Bytes {
    data: *const u8,
    size: usize,
}

#[repr(C)]
pub struct Field {
    key: Bytes,
    value: Bytes,
}

#[repr(C)]
pub struct RichField {
    key: Bytes,
    value: Bytes,
    is_string: u8,
}

impl RichField {
    fn as_value(&self) -> (&[u8], Value<'_>) {
        let key = unsafe { borrow(self.key.data, self.key.size) };
        let value = unsafe { borrow(self.value.data, self.value.size) };
        let value = if self.is_string != 0 {
            Value::String(value)
        } else {
            Value::Raw(value)
        };
        (key, value)
    }
}

#[repr(C)]
pub struct TextPart {
    text: Bytes,
    additional: Bytes,
    kind: u8,
}

#[repr(C)]
pub struct RichNode {
    text: Bytes,
    additional: Bytes,
    id: u64,
    subtree_size: u64,
    first_extra: u64,
    extra_count: u64,
    width: i32,
    height: i32,
    kind: u8,
    date_flags: u8,
}

#[derive(Clone, Copy)]
struct RichTree<'a> {
    nodes: &'a [RichNode],
    extras: &'a [RichField],
}

#[derive(Clone, Copy)]
enum Value<'a> {
    Raw(&'a [u8]),
    String(&'a [u8]),
    Rich(RichTree<'a>),
    RichArray(RichTree<'a>),
}

type Write = extern "C" fn(*mut c_void, *const u8, usize);

// The caller keeps all input buffers alive for the duration of the call.
unsafe fn borrow<'a, T>(data: *const T, size: usize) -> &'a [T] {
    if size == 0 {
        &[]
    } else {
        unsafe { slice::from_raw_parts(data, size) }
    }
}

fn append_string(output: &mut Vec<u8>, mut value: &[u8]) {
    const HEX: &[u8] = b"0123456789ABCDEF";
    output.push(b'"');
    while let Some((&byte, rest)) = value.split_first() {
        value = rest;
        match byte {
            b'\n' => output.extend_from_slice(br"\n"),
            b'\r' => output.extend_from_slice(br"\r"),
            b'\t' => output.extend_from_slice(br"\t"),
            b'"' => output.extend_from_slice(br#"\""#),
            b'\\' => output.extend_from_slice(br"\\"),
            0..=31 => {
                output.extend_from_slice(br"\u00");
                output.push(HEX[usize::from(byte >> 4)]);
                output.push(HEX[usize::from(byte & 15)]);
            }
            0xE2 if rest.starts_with(&[0x80, 0xA8]) => {
                output.extend_from_slice(br"\u2028");
                value = &rest[2..];
            }
            0xE2 if rest.starts_with(&[0x80, 0xA9]) => {
                output.extend_from_slice(br"\u2029");
                value = &rest[2..];
            }
            _ => output.push(byte),
        }
    }
    output.push(b'"');
}

fn newline(output: &mut Vec<u8>, depth: usize) {
    output.push(b'\n');
    output.resize(output.len() + depth, b' ');
}

fn item_start(output: &mut Vec<u8>, depth: usize, had_item: bool) {
    if had_item {
        output.push(b',');
    }
    newline(output, depth);
}

fn object_key(output: &mut Vec<u8>, key: &[u8]) {
    append_string(output, key);
    output.extend_from_slice(b": ");
}

fn close(output: &mut Vec<u8>, depth: usize, delimiter: u8) {
    newline(output, depth);
    output.push(delimiter);
}

fn append_container<T>(
    output: &mut Vec<u8>,
    depth: usize,
    delimiters: [u8; 2],
    items: impl IntoIterator<Item = T>,
    mut append: impl FnMut(&mut Vec<u8>, T),
) {
    output.push(delimiters[0]);
    for (index, item) in items.into_iter().enumerate() {
        item_start(output, depth + 1, index != 0);
        append(output, item);
    }
    close(output, depth, delimiters[1]);
}

fn append_object<'a>(
    output: &mut Vec<u8>,
    depth: usize,
    fields: impl IntoIterator<Item = (&'a [u8], Value<'a>)>,
) {
    let fields = fields
        .into_iter()
        .filter(|(_, value)| !matches!(value, Value::Raw(bytes) if bytes.is_empty()));
    append_container(output, depth, *b"{}", fields, |output, (key, value)| {
        object_key(output, key);
        match value {
            Value::Raw(bytes) => output.extend_from_slice(bytes),
            Value::String(bytes) => append_string(output, bytes),
            Value::Rich(tree) => append_rich_text(output, depth + 1, tree, false),
            Value::RichArray(tree) => append_rich_texts(output, depth + 1, tree),
        }
    });
}

#[no_mangle]
pub unsafe extern "C" fn desktop_export_json_string(
    value: Bytes,
    write: Write,
    context: *mut c_void,
) {
    let mut output = Vec::with_capacity(value.size + 2);
    append_string(&mut output, unsafe { borrow(value.data, value.size) });
    write(context, output.as_ptr(), output.len());
}

#[no_mangle]
pub unsafe extern "C" fn desktop_export_json_object(
    fields: *const Field,
    count: usize,
    depth: usize,
    write: Write,
    context: *mut c_void,
) {
    let mut output = Vec::new();
    let fields = unsafe { borrow(fields, count) }.iter().map(|field| unsafe {
        (
            borrow(field.key.data, field.key.size),
            Value::Raw(borrow(field.value.data, field.value.size)),
        )
    });
    append_object(&mut output, depth, fields);
    write(context, output.as_ptr(), output.len());
}

#[no_mangle]
pub unsafe extern "C" fn desktop_export_json_array(
    items: *const Bytes,
    count: usize,
    depth: usize,
    write: Write,
    context: *mut c_void,
) {
    let mut output = Vec::new();
    let items = unsafe { borrow(items, count) };
    append_container(&mut output, depth, *b"[]", items, |output, item| {
        output.extend_from_slice(unsafe { borrow(item.data, item.size) });
    });
    write(context, output.as_ptr(), output.len());
}

#[no_mangle]
pub unsafe extern "C" fn desktop_export_json_array_parts(
    depth: usize,
    write: Write,
    context: *mut c_void,
) {
    let mut output = vec![b'['];
    item_start(&mut output, depth + 1, false);
    write(context, output.as_ptr(), output.len());
    output.clear();
    item_start(&mut output, depth + 1, true);
    write(context, output.as_ptr(), output.len());
    output.clear();
    close(&mut output, depth, b']');
    write(context, output.as_ptr(), output.len());
}

const PLAIN_TEXT: u8 = 10;

fn append_text_object(output: &mut Vec<u8>, part: &TextPart, text: &[u8], depth: usize) {
    let additional = unsafe { borrow(part.additional.data, part.additional.size) };
    let (kind, extra): (&[u8], Option<(&[u8], Value<'_>)>) = match part.kind {
        0 => (b"unknown", None),
        1 => (b"mention", None),
        2 => (b"hashtag", None),
        3 => (b"bot_command", None),
        4 => (b"link", None),
        5 => (b"email", None),
        6 => (b"bold", None),
        7 => (b"italic", None),
        8 => (b"code", None),
        9 => (b"pre", Some((b"language", Value::String(additional)))),
        PLAIN_TEXT => (b"plain", None),
        11 => (b"text_link", Some((b"href", Value::String(additional)))),
        12 => (b"mention_name", Some((b"user_id", Value::Raw(additional)))),
        13 => (b"phone", None),
        14 => (b"cashtag", None),
        15 => (b"underline", None),
        16 => (b"strikethrough", None),
        17 => (
            b"blockquote",
            Some((
                b"collapsed",
                Value::Raw(if additional.is_empty() {
                    b"false"
                } else {
                    b"true"
                }),
            )),
        ),
        18 => (b"bank_card", None),
        19 => (b"ton_address", None),
        20 => (b"spoiler", None),
        21 => (
            b"custom_emoji",
            Some((b"document_id", Value::String(additional))),
        ),
        _ => unreachable!(),
    };
    let fields: [(&[u8], Value<'_>); 2] = [
        (b"type", Value::String(kind)),
        (b"text", Value::String(text)),
    ];
    append_object(output, depth, fields.into_iter().chain(extra));
}

fn append_text(
    output: &mut Vec<u8>,
    parts: &[TextPart],
    depth: usize,
    serialize_to_objects: bool,
    mut entities: Option<&mut Vec<u8>>,
) {
    if parts.is_empty() {
        if serialize_to_objects {
            output.extend_from_slice(b"[]");
        } else {
            append_string(output, b"");
        }
        if let Some(entities) = entities {
            entities.extend_from_slice(b"[]");
        }
        return;
    }

    let single_plain = !serialize_to_objects && matches!(parts, [part] if part.kind == PLAIN_TEXT);
    if !single_plain {
        output.push(b'[');
    }
    if let Some(entities) = entities.as_deref_mut() {
        entities.push(b'[');
    }
    for (index, part) in parts.iter().enumerate() {
        let had_item = index != 0;
        let text = unsafe { borrow(part.text.data, part.text.size) };
        if !single_plain {
            item_start(output, depth + 1, had_item);
        }
        let start = output.len();
        let as_string = part.kind == PLAIN_TEXT && !serialize_to_objects;
        if as_string {
            append_string(output, text);
        } else {
            append_text_object(output, part, text, depth + 1);
        }
        if let Some(entities) = entities.as_deref_mut() {
            item_start(entities, depth + 1, had_item);
            if as_string {
                append_text_object(entities, part, text, depth + 1);
            } else {
                entities.extend_from_slice(&output[start..]);
            }
        }
    }
    if !single_plain {
        close(output, depth, b']');
    }
    if let Some(entities) = entities {
        close(entities, depth, b']');
    }
}

#[no_mangle]
pub unsafe extern "C" fn desktop_export_json_text(
    parts: *const TextPart,
    count: usize,
    depth: usize,
    serialize_to_objects: u8,
    write: Write,
    context: *mut c_void,
) {
    let mut output = Vec::new();
    let parts = unsafe { borrow(parts, count) };
    append_text(&mut output, parts, depth, serialize_to_objects != 0, None);
    write(context, output.as_ptr(), output.len());
}

#[no_mangle]
pub unsafe extern "C" fn desktop_export_json_text_pair(
    parts: *const TextPart,
    count: usize,
    depth: usize,
    write: action_fields::WriteFields,
    context: *mut c_void,
) {
    use action_fields::{raw, write_fields};

    let mut text = Vec::new();
    let mut entities = Vec::new();
    let parts = unsafe { borrow(parts, count) };
    append_text(&mut text, parts, depth, false, Some(&mut entities));
    write_fields(
        &[(b"text", raw(&text)), (b"text_entities", raw(&entities))],
        write,
        context,
    );
}

#[no_mangle]
pub unsafe extern "C" fn desktop_export_json_item_start(
    key: *const Bytes,
    depth: usize,
    had_item: u8,
    write: Write,
    context: *mut c_void,
) {
    let mut output = Vec::new();
    item_start(&mut output, depth, had_item != 0);
    if let Some(key) = unsafe { key.as_ref() } {
        object_key(&mut output, unsafe { borrow(key.data, key.size) });
    }
    write(context, output.as_ptr(), output.len());
}

#[no_mangle]
pub extern "C" fn desktop_export_json_close(
    depth: usize,
    delimiter: u8,
    write: Write,
    context: *mut c_void,
) {
    let mut output = Vec::with_capacity(depth + 2);
    close(&mut output, depth, delimiter);
    write(context, output.as_ptr(), output.len());
}

impl<'a> RichTree<'a> {
    fn take_first(&mut self) -> Self {
        let (first, rest) = self.nodes.split_at(self.nodes[0].subtree_size as usize);
        self.nodes = rest;
        Self {
            nodes: first,
            extras: self.extras,
        }
    }
}

fn append_rich_texts(output: &mut Vec<u8>, depth: usize, mut tree: RichTree<'_>) {
    if tree.nodes.is_empty() {
        output.extend_from_slice(b"[]");
        return;
    }
    let children = std::iter::from_fn(|| {
        if tree.nodes.is_empty() {
            None
        } else {
            Some(tree.take_first())
        }
    });
    append_container(output, depth, *b"[]", children, |output, child| {
        append_rich_text(output, depth + 1, child, false);
    });
}

fn append_rich_text(output: &mut Vec<u8>, depth: usize, mut tree: RichTree<'_>, omit_type: bool) {
    const KINDS: [&[u8]; 32] = [
        b"empty",
        b"plain",
        b"concat",
        b"bold",
        b"italic",
        b"underline",
        b"strikethrough",
        b"code",
        b"text_link",
        b"email",
        b"phone",
        b"subscript",
        b"superscript",
        b"marked",
        b"anchor",
        b"math",
        b"custom_emoji",
        b"spoiler",
        b"mention",
        b"hashtag",
        b"bot_command",
        b"cashtag",
        b"link",
        b"email",
        b"phone",
        b"bank_card",
        b"ton_address",
        b"mention_name",
        b"formatted_date",
        b"inline_image",
        b"diff",
        b"button",
    ];
    const EMPTY: u8 = 0;
    const PLAIN: u8 = 1;
    const CONCAT: u8 = 2;
    const URL: u8 = 8;
    const EMAIL: u8 = 9;
    const PHONE: u8 = 10;
    const ANCHOR: u8 = 14;
    const MATH: u8 = 15;
    const CUSTOM_EMOJI: u8 = 16;
    const MENTION_NAME: u8 = 27;
    const FORMATTED_DATE: u8 = 28;
    const INLINE_IMAGE: u8 = 29;
    const DIFF: u8 = 30;
    const OMIT: (&[u8], Value<'_>) = (b"", Value::Raw(b""));

    let node = &tree.nodes[0];
    tree.nodes = &tree.nodes[1..];
    let text = Value::String(unsafe { borrow(node.text.data, node.text.size) });
    let additional = Value::String(unsafe { borrow(node.additional.data, node.additional.size) });
    let child = Value::Rich(tree);
    let id;
    let fields: [(&[u8], Value<'_>); 3] = match node.kind {
        EMPTY => [OMIT; 3],
        PLAIN => [(b"text", text), OMIT, OMIT],
        CONCAT => [(b"text", Value::RichArray(tree)), OMIT, OMIT],
        URL => {
            let webpage = if node.id == 0 {
                OMIT
            } else {
                id = node.id.to_string();
                (b"webpage_id", Value::String(id.as_bytes()))
            };
            [(b"href", additional), webpage, (b"text", child)]
        }
        EMAIL => [(b"email", additional), (b"text", child), OMIT],
        PHONE => [(b"phone", additional), (b"text", child), OMIT],
        ANCHOR => [(b"name", additional), (b"text", child), OMIT],
        MATH => [(b"source", additional), OMIT, OMIT],
        CUSTOM_EMOJI => [(b"text", text), (b"document_id", additional), OMIT],
        MENTION_NAME => {
            id = node.id.to_string();
            [
                (b"user_id", Value::String(id.as_bytes())),
                (b"text", child),
                OMIT,
            ]
        }
        INLINE_IMAGE => {
            id = node.id.to_string();
            [(b"document_id", Value::String(id.as_bytes())), OMIT, OMIT]
        }
        DIFF => {
            let current = tree.take_first();
            [
                (b"unsupported", Value::Raw(b"true")),
                (b"text", Value::Rich(current)),
                (b"old_text", Value::Rich(tree)),
            ]
        }
        _ => [(b"text", child), OMIT, OMIT],
    };

    let extra_start = node.first_extra as usize;
    let extras = tree.extras[extra_start..extra_start + node.extra_count as usize]
        .iter()
        .map(RichField::as_value);
    let width;
    let height;
    let suffix: [(&[u8], Value<'_>); 6] = match node.kind {
        FORMATTED_DATE => {
            let keys: [&[u8]; 6] = [
                b"relative",
                b"short_time",
                b"long_time",
                b"short_date",
                b"long_date",
                b"day_of_week",
            ];
            std::array::from_fn(|index| {
                let value: &[u8] = if node.date_flags & (1 << index) != 0 {
                    b"true"
                } else {
                    b"false"
                };
                (keys[index], Value::Raw(value))
            })
        }
        INLINE_IMAGE => {
            width = node.width.to_string();
            height = node.height.to_string();
            [
                (b"width", Value::Raw(width.as_bytes())),
                (b"height", Value::Raw(height.as_bytes())),
                OMIT,
                OMIT,
                OMIT,
                OMIT,
            ]
        }
        _ => [OMIT; 6],
    };
    let kind: &[u8] = KINDS[usize::from(node.kind)];
    let tag = (!omit_type).then_some((&b"type"[..], Value::String(kind)));
    append_object(
        output,
        depth,
        tag.into_iter().chain(fields).chain(extras).chain(suffix),
    );
}

#[no_mangle]
pub unsafe extern "C" fn desktop_export_json_rich_text(
    nodes: *const RichNode,
    count: u64,
    extras: *const RichField,
    extra_count: u64,
    depth: u64,
    omit_type: u8,
    write: Write,
    context: *mut c_void,
) {
    let tree = RichTree {
        nodes: unsafe { borrow(nodes, count as usize) },
        extras: unsafe { borrow(extras, extra_count as usize) },
    };
    let mut output = Vec::new();
    append_rich_text(&mut output, depth as usize, tree, omit_type != 0);
    write(context, output.as_ptr(), output.len());
}
