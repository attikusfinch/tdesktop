use super::{append_open_tag, Bytes, Write};
use std::ffi::c_void;

const HEADING: u8 = 0;
const PARAGRAPH: u8 = 1;
const FOOTER: u8 = 2;
const THINKING: u8 = 3;

#[repr(C)]
pub struct ProseBlock {
    level: i32,
    kind: u8,
}

#[no_mangle]
pub unsafe extern "C" fn tg_export_html_open_prose_block(
    input: &ProseBlock,
    depth: u64,
    context: *mut c_void,
    write: Write,
) -> Bytes {
    let (tag, class, kind): (&[u8], &[u8], &[u8]) = match input.kind {
        HEADING => {
            let tag: &[u8] = match input.level {
                1 => b"h1",
                2 => b"h2",
                3 => b"h3",
                4 => b"h4",
                5 => b"h5",
                _ => b"h6",
            };
            (tag, b"rich_block rich_heading", b"heading")
        }
        PARAGRAPH => (b"p", b"rich_block rich_paragraph", b"paragraph"),
        FOOTER => (b"footer", b"rich_block rich_footer", b"footer"),
        THINKING => (b"p", b"rich_block rich_thinking", b"thinking"),
        _ => {
            return Bytes {
                data: std::ptr::null(),
                size: 0,
            }
        }
    };

    let level = (input.kind == HEADING).then(|| input.level.to_string());
    let attributes = [
        Some((b"class".as_slice(), class)),
        level
            .as_ref()
            .map(|value| (b"data-level".as_slice(), value.as_bytes())),
        Some((b"data-rich-kind".as_slice(), kind)),
        (input.kind != HEADING).then_some((b"dir".as_slice(), b"auto".as_slice())),
    ];
    let mut output = Vec::with_capacity(depth as usize + 96);
    append_open_tag(
        &mut output,
        tag,
        attributes.into_iter().flatten(),
        depth as usize,
        true,
        false,
    );
    unsafe { write(context, output.as_ptr(), output.len()) };
    Bytes {
        data: tag.as_ptr(),
        size: tag.len(),
    }
}
