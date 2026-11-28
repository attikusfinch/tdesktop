use super::{append_close_tag, append_escaped, append_open_tag, Bytes, Write};
use std::ffi::c_void;

const FALLBACK: u8 = 0;
const DIVIDER: u8 = 1;
const ANCHOR: u8 = 2;
const DISPLAY_MATH: u8 = 3;
const INLINE_MATH: u8 = 4;
const INLINE_IMAGE: u8 = 5;

#[repr(C)]
pub struct RichLeafMarkup {
    text: Bytes,
    fallback_kind: Bytes,
    depth: usize,
    document_id: u64,
    width: i32,
    height: i32,
    kind: u8,
}

#[no_mangle]
pub unsafe extern "C" fn tg_export_html_rich_leaf(
    input: &RichLeafMarkup,
    context: *mut c_void,
    write: Write,
) {
    let text = unsafe { input.text.read() };
    let (tag, class, kind, close): (&[u8], &[u8], &[u8], &[u8]) = match input.kind {
        FALLBACK => (
            b"div",
            b"rich_block rich_fallback",
            unsafe { input.fallback_kind.read() },
            b"</div>\n",
        ),
        DIVIDER => (b"hr", b"rich_block rich_divider", b"divider", b""),
        ANCHOR => (b"span", b"rich_block rich_anchor", b"anchor", b"</span>"),
        DISPLAY_MATH => (b"div", b"rich_block rich_math_display", b"math", b"</div>"),
        INLINE_MATH => (b"span", b"rich_math_inline", b"inline-math", b"</span>"),
        INLINE_IMAGE => (
            b"span",
            b"rich_inline_fallback",
            b"inline-image",
            b"</span>",
        ),
        _ => return,
    };
    let (document_id, height, width) = if input.kind == INLINE_IMAGE {
        (
            input.document_id.to_string(),
            input.height.to_string(),
            input.width.to_string(),
        )
    } else {
        (String::new(), String::new(), String::new())
    };
    let mut attributes = Vec::with_capacity(5);
    attributes.push((b"class".as_slice(), class));
    if input.kind == INLINE_IMAGE {
        attributes.push((b"data-document-id", document_id.as_bytes()));
    }
    attributes.push((b"data-rich-kind", kind));
    let body = match input.kind {
        ANCHOR => {
            attributes.push((b"id", text));
            b""
        }
        DISPLAY_MATH | INLINE_MATH => {
            attributes.push((b"dir", b"ltr"));
            text
        }
        INLINE_IMAGE => {
            attributes.push((b"data-source-height", height.as_bytes()));
            attributes.push((b"data-source-width", width.as_bytes()));
            b"Inline image"
        }
        _ => text,
    };

    let block = matches!(input.kind, FALLBACK | DIVIDER);
    let mut output = Vec::new();
    append_open_tag(
        &mut output,
        tag,
        attributes,
        input.depth,
        block,
        close.is_empty(),
    );
    append_escaped(&mut output, body);
    if input.kind == FALLBACK {
        append_close_tag(&mut output, close, input.depth);
    } else {
        output.extend_from_slice(close);
    }
    unsafe { write(context, output.as_ptr(), output.len()) };
}
