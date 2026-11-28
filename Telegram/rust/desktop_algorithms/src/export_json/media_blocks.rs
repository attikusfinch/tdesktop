use std::ffi::c_void;

use super::{append_object, borrow, Bytes, RichField, Value, Write};

#[repr(C)]
pub struct PhotoBlock {
    url: Bytes,
    caption: Bytes,
    fields: *const RichField,
    field_count: usize,
    photo_id: u64,
    webpage_id: u64,
    has_webpage_id: u8,
    spoiler: u8,
}

#[repr(C)]
pub struct DocumentBlock {
    caption: Bytes,
    fields: *const RichField,
    field_count: usize,
    document_id: u64,
    kind: u8,
    autoplay: u8,
    looped: u8,
    spoiler: u8,
}

fn bytes(value: &Bytes) -> &[u8] {
    unsafe { borrow(value.data, value.size) }
}

fn flag(value: u8) -> Value<'static> {
    Value::Raw(if value != 0 { b"true" } else { b"false" })
}

#[no_mangle]
pub unsafe extern "C" fn desktop_export_json_photo_block(
    block: *const PhotoBlock,
    depth: usize,
    write: Write,
    context: *mut c_void,
) {
    let block = unsafe { &*block };
    let photo_id = block.photo_id.to_string();
    let webpage_id = (block.has_webpage_id != 0).then(|| block.webpage_id.to_string());
    let url = if block.url.data.is_null() {
        Value::Raw(b"")
    } else {
        Value::String(bytes(&block.url))
    };
    let head: [(&[u8], Value<'_>); 2] = [
        (b"type", Value::String(b"photo")),
        (b"photo_id", Value::String(photo_id.as_bytes())),
    ];
    let fields = unsafe { borrow(block.fields, block.field_count) };
    let tail: [(&[u8], Value<'_>); 4] = [
        (b"spoiler", flag(block.spoiler)),
        (b"url", url),
        (
            b"webpage_id",
            webpage_id
                .as_ref()
                .map_or(Value::Raw(b""), |id| Value::String(id.as_bytes())),
        ),
        (b"caption", Value::Raw(bytes(&block.caption))),
    ];
    let mut output = Vec::new();
    append_object(
        &mut output,
        depth,
        head.into_iter()
            .chain(fields.iter().map(RichField::as_value))
            .chain(tail),
    );
    write(context, output.as_ptr(), output.len());
}

#[no_mangle]
pub unsafe extern "C" fn desktop_export_json_document_block(
    block: *const DocumentBlock,
    depth: usize,
    write: Write,
    context: *mut c_void,
) {
    let block = unsafe { &*block };
    let kind: &[u8] = match block.kind {
        0 => b"video",
        1 => b"audio",
        2 => b"file",
        _ => unreachable!(),
    };
    let document_id = block.document_id.to_string();
    let head: [(&[u8], Value<'_>); 2] = [
        (b"type", Value::String(kind)),
        (b"document_id", Value::String(document_id.as_bytes())),
    ];
    let fields = unsafe { borrow(block.fields, block.field_count) };
    let flags: [(&[u8], Value<'_>); 3] = [
        (b"autoplay", flag(block.autoplay)),
        (b"loop", flag(block.looped)),
        (b"spoiler", flag(block.spoiler)),
    ];
    let flags = (kind == b"video").then_some(flags).into_iter().flatten();
    let caption = (&b"caption"[..], Value::Raw(bytes(&block.caption)));
    let mut output = Vec::new();
    append_object(
        &mut output,
        depth,
        head.into_iter()
            .chain(fields.iter().map(RichField::as_value))
            .chain(flags)
            .chain(std::iter::once(caption)),
    );
    write(context, output.as_ptr(), output.len());
}
