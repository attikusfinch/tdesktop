use super::{append_object, borrow, Bytes, Value, Write};
use std::ffi::c_void;

#[repr(C)]
pub struct ProseBlock {
    first: Bytes,
    second: Bytes,
    third: Bytes,
    kind: u8,
}

#[no_mangle]
pub unsafe extern "C" fn desktop_export_json_prose_block(
    block: *const ProseBlock,
    depth: usize,
    write: Write,
    context: *mut c_void,
) {
    const OMIT: (&[u8], Value<'_>) = (b"", Value::Raw(b""));
    let block = unsafe { &*block };
    let first = unsafe { borrow(block.first.data, block.first.size) };
    let second = unsafe { borrow(block.second.data, block.second.size) };
    let third = unsafe { borrow(block.third.data, block.third.size) };
    let (kind, fields): (&[u8], [(&[u8], Value<'_>); 3]) = match block.kind {
        0 => (
            b"heading",
            [
                (b"level", Value::Raw(first)),
                (b"text", Value::Raw(second)),
                OMIT,
            ],
        ),
        1 => (b"paragraph", [(b"text", Value::Raw(first)), OMIT, OMIT]),
        2 => (b"footer", [(b"text", Value::Raw(first)), OMIT, OMIT]),
        3 => (b"thinking", [(b"text", Value::Raw(first)), OMIT, OMIT]),
        4 => (
            b"author_date",
            [
                (b"author", Value::Raw(first)),
                (b"date", Value::String(second)),
                (b"date_unixtime", Value::String(third)),
            ],
        ),
        5 => (
            b"code",
            [
                (b"text", Value::Raw(first)),
                (b"language", Value::String(second)),
                OMIT,
            ],
        ),
        6 => (b"divider", [OMIT; 3]),
        7 => (b"anchor", [(b"name", Value::String(first)), OMIT, OMIT]),
        8 => (b"math", [(b"formula", Value::String(first)), OMIT, OMIT]),
        9 => (b"channel", [(b"channel", Value::Raw(first)), OMIT, OMIT]),
        10 => (
            b"related_articles",
            [
                (b"title", Value::Raw(first)),
                (b"articles", Value::Raw(second)),
                OMIT,
            ],
        ),
        11 => (
            b"button_row",
            [
                (b"alignment", Value::String(first)),
                (b"buttons", Value::Raw(second)),
                OMIT,
            ],
        ),
        kind => (
            b"unsupported",
            [
                (
                    b"source_type",
                    Value::String(if kind == 12 {
                        b"page_block_unsupported"
                    } else {
                        b"unknown"
                    }),
                ),
                (b"unsupported", Value::Raw(b"true")),
                OMIT,
            ],
        ),
    };
    let mut output = Vec::new();
    let tag = (b"type".as_slice(), Value::String(kind));
    append_object(&mut output, depth, std::iter::once(tag).chain(fields));
    write(context, output.as_ptr(), output.len());
}
