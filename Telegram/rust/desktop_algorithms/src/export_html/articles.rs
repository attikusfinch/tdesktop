use super::{Bytes, Write};
use std::ffi::c_void;

#[repr(C)]
pub struct ArticleInput {
    title: Bytes,
    author: Bytes,
    date: Bytes,
    description: Bytes,
    file_description: Bytes,
}

#[repr(C)]
pub struct ArticlePlan {
    title: Bytes,
    card_description: Bytes,
    after_card_description: Bytes,
}

#[no_mangle]
pub unsafe extern "C" fn tg_export_html_plan_article(
    input: &ArticleInput,
    plan: &mut ArticlePlan,
    context: *mut c_void,
    write_status: Write,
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
        after_card_description: bytes(after_card_description),
    };

    let author = unsafe { input.author.read() };
    let date = unsafe { input.date.read() };
    let joined;
    let status = match (author.is_empty(), date.is_empty()) {
        (false, false) => {
            joined = [author, b", ", date].concat();
            joined.as_slice()
        }
        (false, true) => author,
        (true, false) => date,
        (true, true) => return,
    };
    unsafe { write_status(context, status.as_ptr(), status.len()) };
}
