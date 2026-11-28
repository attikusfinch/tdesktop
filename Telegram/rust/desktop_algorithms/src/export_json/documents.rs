use std::borrow::Cow;
use std::ffi::c_void;

use super::{append_string, borrow, Bytes, Field};

#[repr(C)]
pub struct DocumentMetadata {
    file_path: Bytes,
    name: Bytes,
    file_size: Bytes,
    thumbnail_path: Bytes,
    thumbnail_size: Bytes,
    sticker_emoji: Bytes,
    performer: Bytes,
    title: Bytes,
    mime: Bytes,
    duration: Bytes,
    width: Bytes,
    height: Bytes,
    ttl: Bytes,
    sticker: u8,
    video_message: u8,
    voice_message: u8,
    animated: u8,
    video_file: u8,
    audio_file: u8,
    spoilered: u8,
}

type WriteFields = extern "C" fn(*mut c_void, *const Field, usize);

fn bytes(value: &Bytes) -> &[u8] {
    unsafe { borrow(value.data, value.size) }
}

fn borrowed(value: &[u8]) -> Bytes {
    Bytes {
        data: value.as_ptr(),
        size: value.len(),
    }
}

#[no_mangle]
pub unsafe extern "C" fn desktop_export_json_document_metadata(
    input: *const DocumentMetadata,
    write: WriteFields,
    context: *mut c_void,
) {
    let input = unsafe { &*input };
    let media_type: &[u8] = [
        (input.sticker, &b"sticker"[..]),
        (input.video_message, &b"video_message"[..]),
        (input.voice_message, &b"voice_message"[..]),
        (input.animated, &b"animation"[..]),
        (input.video_file, &b"video_file"[..]),
        (input.audio_file, &b"audio_file"[..]),
    ]
    .into_iter()
    .find_map(|(enabled, name)| (enabled != 0).then_some(name))
    .unwrap_or_default();
    let width = bytes(&input.width);
    let height = bytes(&input.height);
    let duration = bytes(&input.duration);
    let ttl = bytes(&input.ttl);
    let fields: [(&[u8], &[u8], bool, bool); 15] = [
        (b"file", bytes(&input.file_path), true, true),
        (b"file_name", bytes(&input.name), true, true),
        (b"file_size", bytes(&input.file_size), true, false),
        (b"thumbnail", bytes(&input.thumbnail_path), true, true),
        (
            b"thumbnail_file_size",
            bytes(&input.thumbnail_size),
            true,
            false,
        ),
        (b"media_type", media_type, true, true),
        (
            b"sticker_emoji",
            bytes(&input.sticker_emoji),
            media_type == b"sticker",
            true,
        ),
        (
            b"performer",
            bytes(&input.performer),
            media_type == b"audio_file",
            true,
        ),
        (
            b"title",
            bytes(&input.title),
            media_type == b"audio_file",
            true,
        ),
        (b"mime_type", bytes(&input.mime), true, true),
        (b"duration_seconds", duration, true, false),
        (b"width", width, true, false),
        (b"height", height, true, false),
        (b"media_spoiler", b"true", input.spoilered != 0, false),
        (b"self_destruct_period_seconds", ttl, true, false),
    ];
    let mut values = Vec::with_capacity(fields.len());
    for (key, value, include, is_string) in fields {
        if !include || value.is_empty() {
            continue;
        }
        let value = if is_string {
            let mut escaped = Vec::new();
            append_string(&mut escaped, value);
            Cow::Owned(escaped)
        } else {
            Cow::Borrowed(value)
        };
        values.push((key, value));
    }
    let fields: Vec<_> = values
        .iter()
        .map(|(key, value)| Field {
            key: borrowed(key),
            value: borrowed(value),
        })
        .collect();
    write(context, fields.as_ptr(), fields.len());
}
