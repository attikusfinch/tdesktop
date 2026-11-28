use super::{append_open_tag, Bytes, Write};
use std::ffi::c_void;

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

fn flag(value: bool) -> &'static [u8] {
    if value {
        b"true"
    } else {
        b"false"
    }
}

#[no_mangle]
pub unsafe extern "C" fn tg_export_html_open_embed(
    input: &EmbedInput,
    plan: &mut EmbedPlan,
    depth: usize,
    context: *mut c_void,
    write: Write,
) {
    let source = input.has_poster && input.has_url;
    let poster_id = input.poster_photo_id.to_string();
    let width = input.width.to_string();
    let height = input.height.to_string();
    let mut attributes: Vec<(&[u8], &[u8])> = vec![
        (b"class", b"rich_block rich_media_item rich_embed"),
        (b"data-allow-scrolling", flag(input.allow_scrolling)),
        (b"data-full-width", flag(input.full_width)),
    ];
    if input.has_poster {
        attributes.push((b"data-poster-photo-id", poster_id.as_bytes()));
    }
    attributes.push((b"data-rich-has-meta", flag(source && input.url.size != 0)));
    attributes.push((b"data-rich-kind", b"embed"));
    if input.has_height {
        attributes.push((b"data-source-height", height.as_bytes()));
    }
    if input.has_width {
        attributes.push((b"data-source-width", width.as_bytes()));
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
    let mut output = Vec::new();
    append_open_tag(&mut output, b"figure", attributes, depth, true, false);
    unsafe { write(context, output.as_ptr(), output.len()) };
}

#[no_mangle]
pub unsafe extern "C" fn tg_export_html_open_embed_post(
    input: &EmbedPostInput,
    card: &mut EmbedCard,
    depth: usize,
    context: *mut c_void,
    write: Write,
) {
    let webpage = input.webpage_id.to_string();
    let photo = input.author_photo_id.to_string();
    let date = input.date.to_string();
    let attributes: [(&[u8], &[u8]); 8] = [
        (b"class", b"rich_block rich_embed_post"),
        (b"data-author-photo-id", photo.as_bytes()),
        (b"data-date", date.as_bytes()),
        (b"data-rich-has-items", flag(input.has_items)),
        (b"data-rich-has-meta", flag(input.url.size != 0)),
        (b"data-rich-items-end-media", flag(input.items_end_media)),
        (b"data-rich-kind", b"embed-post"),
        (b"data-webpage-id", webpage.as_bytes()),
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
    let mut output = Vec::new();
    append_open_tag(&mut output, b"section", attributes, depth, true, false);
    unsafe { write(context, output.as_ptr(), output.len()) };
}
