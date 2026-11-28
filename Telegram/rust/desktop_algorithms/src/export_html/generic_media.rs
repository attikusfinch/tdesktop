use super::{append_close_tag, append_open_tag, open_div, text_div, Bytes, Write};
use std::ffi::c_void;

#[repr(C)]
pub struct GenericMediaCard {
    classes: Bytes,
    href: Bytes,
    thumb: Bytes,
    title: Bytes,
    description: Bytes,
    status: Bytes,
    depth: usize,
    has_link: bool,
    has_thumb: bool,
}

#[no_mangle]
pub unsafe extern "C" fn tg_export_html_generic_media(
    input: &GenericMediaCard,
    context: *mut c_void,
    write: Write,
) {
    let mut output = Vec::new();
    let depth = input.depth;
    let classes = unsafe { input.classes.read() };
    open_div(&mut output, b"media_wrap clearfix", depth);
    let card_close: &[u8] = if input.has_link {
        let class = [b"media clearfix pull_left block_link ".as_slice(), classes].concat();
        append_open_tag(
            &mut output,
            b"a",
            [
                (b"class".as_slice(), class.as_slice()),
                (b"href".as_slice(), unsafe { input.href.read() }),
            ],
            depth + 1,
            true,
            false,
        );
        b"</a>\n"
    } else {
        let class = [b"media clearfix pull_left ".as_slice(), classes].concat();
        open_div(&mut output, &class, depth + 1);
        b"</div>\n"
    };
    if input.has_thumb {
        append_open_tag(
            &mut output,
            b"img",
            [
                (b"class".as_slice(), b"thumb pull_left".as_slice()),
                (b"src".as_slice(), unsafe { input.thumb.read() }),
            ],
            depth + 2,
            true,
            true,
        );
    } else {
        open_div(&mut output, b"fill pull_left", depth + 2);
        append_close_tag(&mut output, b"</div>\n", depth + 2);
    }
    open_div(&mut output, b"body", depth + 2);
    for (class, text) in [
        (b"title bold".as_slice(), unsafe { input.title.read() }),
        (b"description".as_slice(), unsafe {
            input.description.read()
        }),
        (b"status details".as_slice(), unsafe { input.status.read() }),
    ] {
        if !text.is_empty() {
            text_div(&mut output, class, text, depth + 3);
        }
    }
    append_close_tag(&mut output, b"</div>\n", depth + 2);
    append_close_tag(&mut output, card_close, depth + 1);
    append_close_tag(&mut output, b"</div>\n", depth);
    unsafe { write(context, output.as_ptr(), output.len()) };
}
