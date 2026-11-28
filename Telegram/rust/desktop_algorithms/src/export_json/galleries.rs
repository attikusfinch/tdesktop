use std::ffi::c_void;

use super::{append_object, borrow, Bytes, Value, Write};

#[repr(C)]
pub struct RichCaption {
    text: Bytes,
    credit: Bytes,
}

#[repr(C)]
pub struct RichMessage {
    blocks: Bytes,
    rtl: u8,
    part: u8,
}

#[repr(C)]
pub struct RichGalleryBlock {
    content: Bytes,
    caption: Bytes,
    kind: u8,
}

#[repr(C)]
pub struct RichMapBlock {
    geo: Bytes,
    zoom: Bytes,
    width: Bytes,
    height: Bytes,
    caption: Bytes,
    input: u8,
}

fn raw(value: &Bytes) -> Value<'_> {
    Value::Raw(unsafe { borrow(value.data, value.size) })
}

fn flag(value: u8) -> Value<'static> {
    Value::Raw(if value != 0 { b"true" } else { b"false" })
}

#[no_mangle]
pub unsafe extern "C" fn desktop_export_json_rich_caption(
    value: *const RichCaption,
    depth: usize,
    write: Write,
    context: *mut c_void,
) {
    let value = unsafe { &*value };

    let fields: [(&[u8], Value<'_>); 2] =
        [(b"text", raw(&value.text)), (b"credit", raw(&value.credit))];
    let mut output = Vec::new();
    append_object(&mut output, depth, fields);
    write(context, output.as_ptr(), output.len());
}

#[no_mangle]
pub unsafe extern "C" fn desktop_export_json_rich_message(
    value: *const RichMessage,
    depth: usize,
    write: Write,
    context: *mut c_void,
) {
    let value = unsafe { &*value };

    let fields: [(&[u8], Value<'_>); 3] = [
        (b"rtl", flag(value.rtl)),
        (b"part", flag(value.part)),
        (b"blocks", raw(&value.blocks)),
    ];
    let mut output = Vec::new();
    append_object(&mut output, depth, fields);
    write(context, output.as_ptr(), output.len());
}

#[no_mangle]
pub unsafe extern "C" fn desktop_export_json_rich_gallery_block(
    value: *const RichGalleryBlock,
    depth: usize,
    write: Write,
    context: *mut c_void,
) {
    let value = unsafe { &*value };
    let (kind, key): (&[u8], &[u8]) = match value.kind {
        0 => (b"cover", b"block"),
        1 => (b"collage", b"items"),
        2 => (b"slideshow", b"items"),
        _ => unreachable!(),
    };
    let fields: [(&[u8], Value<'_>); 3] = [
        (b"type", Value::String(kind)),
        (key, raw(&value.content)),
        (b"caption", raw(&value.caption)),
    ];
    let mut output = Vec::new();
    append_object(&mut output, depth, fields);
    write(context, output.as_ptr(), output.len());
}

#[no_mangle]
pub unsafe extern "C" fn desktop_export_json_rich_map_block(
    value: *const RichMapBlock,
    depth: usize,
    write: Write,
    context: *mut c_void,
) {
    let value = unsafe { &*value };

    let fields: [(&[u8], Value<'_>); 6] = [
        (
            b"type",
            Value::String(if value.input != 0 {
                b"input_map"
            } else {
                b"map"
            }),
        ),
        (b"geo", raw(&value.geo)),
        (b"zoom", raw(&value.zoom)),
        (b"width", raw(&value.width)),
        (b"height", raw(&value.height)),
        (b"caption", raw(&value.caption)),
    ];
    let mut output = Vec::new();
    append_object(&mut output, depth, fields);
    write(context, output.as_ptr(), output.len());
}
