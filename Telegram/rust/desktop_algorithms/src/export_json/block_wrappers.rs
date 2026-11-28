use super::{append_object, borrow, Bytes, Value, Write};
use std::ffi::c_void;

#[repr(C)]
pub struct ListBlock {
    items: Bytes,
    list_type: Bytes,
    start: i32,
    ordered: u8,
    reversed: u8,
    has_start: u8,
}

#[repr(C)]
pub struct QuoteBlock {
    content: Bytes,
    caption: Bytes,
    has_blocks: u8,
    pullquote: u8,
}

#[repr(C)]
pub struct TableBlock {
    title: Bytes,
    rows: Bytes,
    bordered: u8,
    striped: u8,
    compact: u8,
}

#[repr(C)]
pub struct DetailsBlock {
    title: Bytes,
    blocks: Bytes,
    open: u8,
}

fn raw(value: &Bytes) -> Value<'_> {
    Value::Raw(unsafe { borrow(value.data, value.size) })
}

fn flag(value: u8) -> Value<'static> {
    Value::Raw(if value != 0 { b"true" } else { b"false" })
}

#[no_mangle]
pub unsafe extern "C" fn desktop_export_json_list_block(
    block: *const ListBlock,
    depth: usize,
    write: Write,
    context: *mut c_void,
) {
    let block = unsafe { &*block };
    let ordered = block.ordered != 0;
    let start = (ordered && block.has_start != 0).then(|| block.start.to_string());
    let list_type = if ordered && !block.list_type.data.is_null() {
        Value::String(unsafe { borrow(block.list_type.data, block.list_type.size) })
    } else {
        Value::Raw(b"")
    };
    let fields: [(&[u8], Value<'_>); 6] = [
        (b"type", Value::String(b"list")),
        (
            b"kind",
            Value::String(if ordered { b"ordered" } else { b"bullet" }),
        ),
        (
            b"reversed",
            if ordered {
                flag(block.reversed)
            } else {
                Value::Raw(b"")
            },
        ),
        (
            b"start",
            Value::Raw(start.as_deref().unwrap_or("").as_bytes()),
        ),
        (b"list_type", list_type),
        (b"items", raw(&block.items)),
    ];
    let mut output = Vec::new();
    append_object(&mut output, depth, fields);
    write(context, output.as_ptr(), output.len());
}

#[no_mangle]
pub unsafe extern "C" fn desktop_export_json_quote_block(
    block: *const QuoteBlock,
    depth: usize,
    write: Write,
    context: *mut c_void,
) {
    let block = unsafe { &*block };
    let content: &[u8] = if block.has_blocks != 0 {
        b"blocks"
    } else {
        b"text"
    };
    let fields: [(&[u8], Value<'_>); 5] = [
        (b"type", Value::String(b"quote")),
        (b"content", Value::String(content)),
        (b"pullquote", flag(block.pullquote)),
        (content, raw(&block.content)),
        (b"caption", raw(&block.caption)),
    ];
    let mut output = Vec::new();
    append_object(&mut output, depth, fields);
    write(context, output.as_ptr(), output.len());
}

#[no_mangle]
pub unsafe extern "C" fn desktop_export_json_table_block(
    block: *const TableBlock,
    depth: usize,
    write: Write,
    context: *mut c_void,
) {
    let block = unsafe { &*block };
    let fields: [(&[u8], Value<'_>); 6] = [
        (b"type", Value::String(b"table")),
        (b"title", raw(&block.title)),
        (b"bordered", flag(block.bordered)),
        (b"striped", flag(block.striped)),
        (b"compact", flag(block.compact)),
        (b"rows", raw(&block.rows)),
    ];
    let mut output = Vec::new();
    append_object(&mut output, depth, fields);
    write(context, output.as_ptr(), output.len());
}

#[no_mangle]
pub unsafe extern "C" fn desktop_export_json_details_block(
    block: *const DetailsBlock,
    depth: usize,
    write: Write,
    context: *mut c_void,
) {
    let block = unsafe { &*block };
    let fields: [(&[u8], Value<'_>); 4] = [
        (b"type", Value::String(b"details")),
        (b"title", raw(&block.title)),
        (b"open", flag(block.open)),
        (b"blocks", raw(&block.blocks)),
    ];
    let mut output = Vec::new();
    append_object(&mut output, depth, fields);
    write(context, output.as_ptr(), output.len());
}
