use super::{append_open_tag, open_div, Write};
use std::ffi::c_void;

#[no_mangle]
pub unsafe extern "C" fn tg_export_html_open_rich_quote(
    pullquote: bool,
    blocks: bool,
    depth: usize,
    context: *mut c_void,
    write: Write,
) {
    let (tag, class, kind): (&[u8], &[u8], &[u8]) = if pullquote {
        (
            b"aside",
            b"rich_block rich_quote rich_pullquote",
            b"pullquote",
        )
    } else if blocks {
        (b"blockquote", b"rich_block rich_quote", b"quote-blocks")
    } else {
        (b"blockquote", b"rich_block rich_quote", b"quote")
    };
    let mut output = Vec::with_capacity(2 * depth + 128);
    append_open_tag(
        &mut output,
        tag,
        [(b"class".as_slice(), class), (b"data-rich-kind", kind)],
        depth,
        true,
        false,
    );
    open_div(&mut output, b"rich_quote_body", depth + 1);
    unsafe { write(context, output.as_ptr(), output.len()) };
}

#[no_mangle]
pub unsafe extern "C" fn tg_export_html_open_rich_details(
    open: bool,
    depth: usize,
    context: *mut c_void,
    write: Write,
) {
    let attributes = [
        Some((b"class".as_slice(), b"rich_block rich_details".as_slice())),
        Some((b"data-rich-kind".as_slice(), b"details".as_slice())),
        open.then_some((b"open".as_slice(), b"".as_slice())),
    ];
    let mut output = Vec::with_capacity(2 * depth + 96);
    append_open_tag(
        &mut output,
        b"details",
        attributes.into_iter().flatten(),
        depth,
        true,
        false,
    );
    append_open_tag(&mut output, b"summary", [], depth + 1, true, false);
    unsafe { write(context, output.as_ptr(), output.len()) };
}
