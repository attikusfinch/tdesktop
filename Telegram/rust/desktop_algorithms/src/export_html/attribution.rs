use super::{append_close_tag, append_escaped, append_open_tag, Bytes, Write};
use std::ffi::c_void;

#[repr(C)]
pub struct RichCaptionMarkup {
    text: Bytes,
    credit: Bytes,
    depth: usize,
}

#[repr(C)]
pub struct RichSourceAttribution {
    source: Bytes,
    href: Bytes,
    depth: usize,
    embed_post: bool,
}

#[no_mangle]
pub unsafe extern "C" fn tg_export_html_rich_caption(
    input: &RichCaptionMarkup,
    context: *mut c_void,
    write: Write,
) {
    let text = unsafe { input.text.read() };
    let credit = unsafe { input.credit.read() };
    if text.is_empty() && credit.is_empty() {
        return;
    }
    let depth = input.depth;
    let mut output = Vec::new();
    append_open_tag(
        &mut output,
        b"figcaption",
        [
            (b"class".as_slice(), b"rich_media_caption".as_slice()),
            (b"dir".as_slice(), b"auto".as_slice()),
        ],
        depth,
        true,
        false,
    );
    for (fragment, tag, class, close) in [
        (
            text,
            b"div".as_slice(),
            b"rich_caption_text".as_slice(),
            b"</div>\n".as_slice(),
        ),
        (
            credit,
            b"cite".as_slice(),
            b"rich_caption_credit".as_slice(),
            b"</cite>\n".as_slice(),
        ),
    ] {
        if !fragment.is_empty() {
            append_open_tag(
                &mut output,
                tag,
                [(b"class".as_slice(), class)],
                depth + 1,
                true,
                false,
            );
            output.extend_from_slice(fragment);
            append_close_tag(&mut output, close, depth + 1);
        }
    }
    append_close_tag(&mut output, b"</figcaption>\n", depth);
    unsafe { write(context, output.as_ptr(), output.len()) };
}

#[no_mangle]
pub unsafe extern "C" fn tg_export_html_source_attribution(
    input: &RichSourceAttribution,
    context: *mut c_void,
    write: Write,
) {
    let source = unsafe { input.source.read() };
    if source.is_empty() {
        return;
    }
    let href = unsafe { input.href.read() };
    let class = if input.embed_post {
        b"rich_embed_post_meta".as_slice()
    } else {
        b"rich_source_meta".as_slice()
    };
    let mut output = Vec::new();
    append_open_tag(
        &mut output,
        b"div",
        [(b"class".as_slice(), class)],
        input.depth,
        true,
        false,
    );
    let close = if href.is_empty() {
        append_open_tag(
            &mut output,
            b"span",
            [(b"class".as_slice(), b"rich_source_text".as_slice())],
            input.depth + 1,
            false,
            false,
        );
        b"</span>".as_slice()
    } else {
        append_open_tag(
            &mut output,
            b"a",
            [
                (b"class".as_slice(), b"rich_source_link".as_slice()),
                (b"href".as_slice(), href),
            ],
            input.depth + 1,
            false,
            false,
        );
        b"</a>".as_slice()
    };
    append_escaped(&mut output, source);
    output.extend_from_slice(close);
    append_close_tag(&mut output, b"</div>\n", input.depth);
    unsafe { write(context, output.as_ptr(), output.len()) };
}
