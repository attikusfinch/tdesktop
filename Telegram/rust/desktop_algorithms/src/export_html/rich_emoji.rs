use super::{append_open_tag, Bytes, Write};
use std::ffi::c_void;

#[repr(C)]
pub struct RichCustomEmoji {
    document_id: Bytes,
    alt: Bytes,
    href: Bytes,
    onclick: Bytes,
    linked: bool,
    inert: bool,
}

#[no_mangle]
pub unsafe extern "C" fn tg_export_html_rich_custom_emoji(
    input: &RichCustomEmoji,
    context: *mut c_void,
    write: Write,
) {
    let mut output = Vec::new();
    append_open_tag(
        &mut output,
        b"span",
        [
            (b"class".as_slice(), b"rich_custom_emoji".as_slice()),
            (b"data-document-id", unsafe { input.document_id.read() }),
        ],
        0,
        false,
        false,
    );
    if input.linked {
        if input.inert {
            output.extend_from_slice(b"<span class=\"rich_inert_link\">");
        } else {
            let href = unsafe { input.href.read() };
            let onclick = unsafe { input.onclick.read() };
            let attributes = [(b"href".as_slice(), href), (b"onclick".as_slice(), onclick)];
            let count = if onclick.is_empty() { 1 } else { 2 };
            append_open_tag(
                &mut output,
                b"a",
                attributes[..count].iter().copied(),
                0,
                false,
                false,
            );
        }
    }
    output.extend_from_slice(unsafe { input.alt.read() });
    if input.linked {
        output.extend_from_slice(if input.inert { b"</span>" } else { b"</a>" });
    }
    output.extend_from_slice(b"</span>");
    unsafe { write(context, output.as_ptr(), output.len()) };
}
