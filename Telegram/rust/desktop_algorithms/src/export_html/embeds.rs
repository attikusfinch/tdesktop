use super::{Attribute, Bytes};
use std::ffi::c_void;

type WriteAttributes = unsafe extern "C" fn(*mut c_void, *const Attribute, usize);

#[repr(C)]
pub struct EmbedInput {
    url: Bytes,
    poster_photo_id: u64,
    width: i32,
    height: i32,
    has_url: bool,
    has_poster: bool,
    has_width: bool,
    has_height: bool,
    full_width: bool,
    allow_scrolling: bool,
}

#[repr(C)]
pub struct EmbedCard {
    title: Bytes,
    classes: Bytes,
}

#[repr(C)]
pub struct EmbedPlan {
    card: EmbedCard,
    poster: bool,
    source: bool,
    card_url: bool,
}

#[repr(C)]
pub struct EmbedPostInput {
    author: Bytes,
    url: Bytes,
    webpage_id: u64,
    author_photo_id: u64,
    date: i64,
    has_items: bool,
    items_end_media: bool,
}

fn bytes(value: &[u8]) -> Bytes {
    Bytes {
        data: value.as_ptr(),
        size: value.len(),
    }
}

fn attribute(name: &[u8], value: &[u8]) -> Attribute {
    Attribute {
        name: bytes(name),
        value: bytes(value),
    }
}

fn flag(value: bool) -> &'static [u8] {
    if value {
        b"true"
    } else {
        b"false"
    }
}

#[no_mangle]
pub unsafe extern "C" fn tg_export_html_plan_embed(
    input: &EmbedInput,
    plan: &mut EmbedPlan,
    context: *mut c_void,
    write: WriteAttributes,
) {
    let source = input.has_poster && input.has_url;
    let poster_id = input.poster_photo_id.to_string();
    let width = input.width.to_string();
    let height = input.height.to_string();
    let mut attributes = vec![
        attribute(b"class", b"rich_block rich_media_item rich_embed"),
        attribute(b"data-rich-kind", b"embed"),
        attribute(b"data-full-width", flag(input.full_width)),
        attribute(b"data-allow-scrolling", flag(input.allow_scrolling)),
        attribute(b"data-rich-has-meta", flag(source && input.url.size != 0)),
    ];
    if input.has_poster {
        attributes.push(attribute(b"data-poster-photo-id", poster_id.as_bytes()));
    }
    if input.has_width {
        attributes.push(attribute(b"data-source-width", width.as_bytes()));
    }
    if input.has_height {
        attributes.push(attribute(b"data-source-height", height.as_bytes()));
    }
    *plan = EmbedPlan {
        card: EmbedCard {
            title: bytes(b"Embed"),
            classes: bytes(b"media_file"),
        },
        poster: input.has_poster,
        source,
        card_url: !input.has_poster && input.has_url,
    };
    unsafe { write(context, attributes.as_ptr(), attributes.len()) };
}

#[no_mangle]
pub unsafe extern "C" fn tg_export_html_plan_embed_post(
    input: &EmbedPostInput,
    card: &mut EmbedCard,
    context: *mut c_void,
    write: WriteAttributes,
) {
    let webpage = input.webpage_id.to_string();
    let photo = input.author_photo_id.to_string();
    let date = input.date.to_string();
    let attributes = [
        attribute(b"class", b"rich_block rich_embed_post"),
        attribute(b"data-rich-kind", b"embed-post"),
        attribute(b"data-webpage-id", webpage.as_bytes()),
        attribute(b"data-author-photo-id", photo.as_bytes()),
        attribute(b"data-date", date.as_bytes()),
        attribute(b"data-rich-has-meta", flag(input.url.size != 0)),
        attribute(b"data-rich-has-items", flag(input.has_items)),
        attribute(b"data-rich-items-end-media", flag(input.items_end_media)),
    ];
    let author = unsafe { input.author.read() };
    *card = EmbedCard {
        title: bytes(if author.is_empty() {
            b"Embed post"
        } else {
            author
        }),
        classes: bytes(b"media_contact"),
    };
    unsafe { write(context, attributes.as_ptr(), attributes.len()) };
}
