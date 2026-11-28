use super::{append_open_tag, text_div, Bytes, Write};
use std::ffi::c_void;

#[repr(C)]
pub struct ArticleInput {
    title: Bytes,
    author: Bytes,
    date: Bytes,
    description: Bytes,
    file_description: Bytes,
    webpage_id: u64,
    photo_id: u64,
    published_date: i64,
    index: i32,
    has_photo: bool,
    has_date: bool,
}

#[repr(C)]
pub struct ArticlePlan {
    title: Bytes,
    card_description: Bytes,
}

#[no_mangle]
pub unsafe extern "C" fn tg_export_html_open_related_article(
    input: &ArticleInput,
    plan: &mut ArticlePlan,
    depth: usize,
    opening: *mut c_void,
    after_card: *mut c_void,
    status: *mut c_void,
    write: Write,
) {
    let title = unsafe { input.title.read() };
    let title = if title.is_empty() {
        b"Related article"
    } else {
        title
    };
    let description = unsafe { input.description.read() };
    let file_description = unsafe { input.file_description.read() };
    let (card_description, after_card_description) = if !file_description.is_empty() {
        (file_description, description)
    } else {
        (description, &[][..])
    };
    let bytes = |value: &[u8]| Bytes {
        data: value.as_ptr(),
        size: value.len(),
    };
    *plan = ArticlePlan {
        title: bytes(title),
        card_description: bytes(card_description),
    };

    let index = input.index.to_string();
    let webpage_id = input.webpage_id.to_string();
    let photo_id = input.has_photo.then(|| input.photo_id.to_string());
    let published_date = input.has_date.then(|| input.published_date.to_string());
    let attributes: [Option<(&[u8], &[u8])>; 5] = [
        Some((b"class", b"rich_related_article")),
        photo_id
            .as_ref()
            .map(|id| (b"data-photo-id".as_slice(), id.as_bytes())),
        published_date
            .as_ref()
            .map(|date| (b"data-published-date".as_slice(), date.as_bytes())),
        Some((b"data-rich-article-index", index.as_bytes())),
        Some((b"data-webpage-id", webpage_id.as_bytes())),
    ];
    let mut output = Vec::with_capacity(depth + 192);
    append_open_tag(
        &mut output,
        b"article",
        attributes.into_iter().flatten(),
        depth,
        true,
        false,
    );
    unsafe { write(opening, output.as_ptr(), output.len()) };

    if !after_card_description.is_empty() {
        output.clear();
        text_div(
            &mut output,
            b"rich_article_description",
            after_card_description,
            depth + 1,
        );
        unsafe { write(after_card, output.as_ptr(), output.len()) };
    }

    let author = unsafe { input.author.read() };
    let date = unsafe { input.date.read() };
    let joined;
    let status_bytes = match (author.is_empty(), date.is_empty()) {
        (false, false) => {
            joined = [author, b", ", date].concat();
            joined.as_slice()
        }
        (false, true) => author,
        (true, false) => date,
        (true, true) => return,
    };
    unsafe { write(status, status_bytes.as_ptr(), status_bytes.len()) };
}
