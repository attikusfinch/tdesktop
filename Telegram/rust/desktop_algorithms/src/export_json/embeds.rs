use std::ffi::c_void;

use super::{append_object, borrow, Bytes, RichField, Value, Write};

#[repr(C)]
pub struct Embed {
    url: Bytes,
    html: Bytes,
    caption: Bytes,
    photo_fields: *const RichField,
    photo_field_count: usize,
    poster_photo_id: u64,
    width: i32,
    height: i32,
    has_poster_photo: u8,
    has_width: u8,
    has_height: u8,
    full_width: u8,
    allow_scrolling: u8,
}

#[repr(C)]
pub struct EmbedPost {
    url: Bytes,
    author: Bytes,
    date: Bytes,
    unixtime: Bytes,
    blocks: Bytes,
    caption: Bytes,
    photo_fields: *const RichField,
    photo_field_count: usize,
    webpage_id: u64,
    author_photo_id: u64,
}

fn bytes(value: &Bytes) -> &[u8] {
    unsafe { borrow(value.data, value.size) }
}

fn optional_string(value: &Bytes) -> Value<'_> {
    if value.data.is_null() {
        Value::Raw(b"")
    } else {
        Value::String(bytes(value))
    }
}

fn flag(value: u8) -> Value<'static> {
    Value::Raw(if value != 0 { b"true" } else { b"false" })
}

#[no_mangle]
pub unsafe extern "C" fn desktop_export_json_embed(
    embed: *const Embed,
    depth: usize,
    write: Write,
    context: *mut c_void,
) {
    let embed = unsafe { &*embed };
    let poster = (embed.has_poster_photo != 0).then(|| embed.poster_photo_id.to_string());
    let width = (embed.has_width != 0).then(|| embed.width.to_string());
    let height = (embed.has_height != 0).then(|| embed.height.to_string());
    let photo_fields = unsafe { borrow(embed.photo_fields, embed.photo_field_count) };
    let head: [(&[u8], Value<'_>); 3] = [
        (b"type", Value::String(b"embed")),
        (b"url", optional_string(&embed.url)),
        (b"html", optional_string(&embed.html)),
    ];
    let poster = poster
        .as_ref()
        .map(|id| (&b"poster_photo_id"[..], Value::String(id.as_bytes())));
    let tail: [(&[u8], Value<'_>); 5] = [
        (
            b"width",
            Value::Raw(width.as_deref().unwrap_or("").as_bytes()),
        ),
        (
            b"height",
            Value::Raw(height.as_deref().unwrap_or("").as_bytes()),
        ),
        (b"full_width", flag(embed.full_width)),
        (b"allow_scrolling", flag(embed.allow_scrolling)),
        (b"caption", Value::Raw(bytes(&embed.caption))),
    ];
    let mut output = Vec::new();
    append_object(
        &mut output,
        depth,
        head.into_iter()
            .chain(poster)
            .chain(photo_fields.iter().map(RichField::as_value))
            .chain(tail),
    );
    write(context, output.as_ptr(), output.len());
}

#[no_mangle]
pub unsafe extern "C" fn desktop_export_json_embed_post(
    post: *const EmbedPost,
    depth: usize,
    write: Write,
    context: *mut c_void,
) {
    let post = unsafe { &*post };
    let webpage_id = post.webpage_id.to_string();
    let author_photo_id = post.author_photo_id.to_string();
    let photo_fields = unsafe { borrow(post.photo_fields, post.photo_field_count) };
    let head: [(&[u8], Value<'_>); 4] = [
        (b"type", Value::String(b"embed_post")),
        (b"url", Value::String(bytes(&post.url))),
        (b"webpage_id", Value::String(webpage_id.as_bytes())),
        (
            b"author_photo_id",
            Value::String(author_photo_id.as_bytes()),
        ),
    ];
    let tail: [(&[u8], Value<'_>); 5] = [
        (b"author", Value::String(bytes(&post.author))),
        (b"date", Value::String(bytes(&post.date))),
        (b"date_unixtime", Value::String(bytes(&post.unixtime))),
        (b"blocks", Value::Raw(bytes(&post.blocks))),
        (b"caption", Value::Raw(bytes(&post.caption))),
    ];
    let mut output = Vec::new();
    append_object(
        &mut output,
        depth,
        head.into_iter()
            .chain(photo_fields.iter().map(RichField::as_value))
            .chain(tail),
    );
    write(context, output.as_ptr(), output.len());
}
