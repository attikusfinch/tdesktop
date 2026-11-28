use super::{append_close_tag, append_open_tag, open_div, text_div, Bytes, Write};
use std::ffi::c_void;

#[repr(C)]
pub struct PageHeaderInput {
    header: Bytes,
    path: Bytes,
    depth: usize,
    linked: bool,
}

#[repr(C)]
pub struct PaginationInput {
    path: Bytes,
    depth: usize,
    next: bool,
}

#[repr(C)]
pub struct MessageLinkInput {
    path: Bytes,
    text: Bytes,
    message_id: i32,
    local: bool,
}

#[no_mangle]
pub unsafe extern "C" fn tg_export_html_render_page_header(
    input: &PageHeaderInput,
    context: *mut c_void,
    write: Write,
) {
    let depth = input.depth;
    let mut output = Vec::new();
    open_div(&mut output, b"page_header", depth);
    let content_close: &[u8] = if input.linked {
        append_open_tag(
            &mut output,
            b"a",
            [
                (b"class".as_slice(), b"content block_link".as_slice()),
                (b"href", unsafe { input.path.read() }),
                (b"onclick", b"return GoBack(this)"),
            ],
            depth + 1,
            true,
            false,
        );
        b"</a>\n"
    } else {
        open_div(&mut output, b"content", depth + 1);
        b"</div>\n"
    };
    text_div(
        &mut output,
        b"text bold",
        unsafe { input.header.read() },
        depth + 2,
    );
    append_close_tag(&mut output, content_close, depth + 1);
    append_close_tag(&mut output, b"</div>\n", depth);
    unsafe { write(context, output.as_ptr(), output.len()) };
}

#[no_mangle]
pub unsafe extern "C" fn tg_export_html_render_pagination(
    input: &PaginationInput,
    context: *mut c_void,
    write: Write,
) {
    let mut output = Vec::new();
    append_open_tag(
        &mut output,
        b"a",
        [
            (b"class".as_slice(), b"pagination block_link".as_slice()),
            (b"href", unsafe { input.path.read() }),
        ],
        input.depth,
        true,
        false,
    );
    output.extend_from_slice(if input.next {
        b"Next messages"
    } else {
        b"Previous messages"
    });
    append_close_tag(&mut output, b"</a>\n", input.depth);
    unsafe { write(context, output.as_ptr(), output.len()) };
}

#[no_mangle]
pub unsafe extern "C" fn tg_export_html_render_message_link(
    input: &MessageLinkInput,
    context: *mut c_void,
    write: Write,
) {
    let id = input.message_id.to_string();
    let mut output = b"<a href=\"".to_vec();
    output.extend_from_slice(unsafe { input.path.read() });
    output.extend_from_slice(b"#go_to_message");
    output.extend_from_slice(id.as_bytes());
    if input.local {
        output.extend_from_slice(b"\" onclick=\"return GoToMessage(");
        output.extend_from_slice(id.as_bytes());
        output.push(b')');
    }
    output.extend_from_slice(b"\">");
    output.extend_from_slice(unsafe { input.text.read() });
    output.extend_from_slice(b"</a>");
    unsafe { write(context, output.as_ptr(), output.len()) };
}
