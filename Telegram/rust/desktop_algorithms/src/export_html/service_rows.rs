use super::{append_close_tag, append_open_tag, open_div, Bytes, Write};
use std::ffi::c_void;

#[repr(C)]
pub struct ServiceRowInput {
    body: Bytes,
    avatar: Bytes,
    depth: usize,
    message_id: i32,
    has_avatar: bool,
}

#[no_mangle]
pub unsafe extern "C" fn tg_export_html_service_row(
    input: &ServiceRowInput,
    context: *mut c_void,
    write: Write,
) {
    let mut output = Vec::new();
    let id = format!("message{}", input.message_id);
    append_open_tag(
        &mut output,
        b"div",
        [
            (b"class".as_slice(), b"message service".as_slice()),
            (b"id".as_slice(), id.as_bytes()),
        ],
        input.depth,
        true,
        false,
    );
    let inner_depth = input.depth + 1;
    open_div(&mut output, b"body details", inner_depth);
    output.extend_from_slice(unsafe { input.body.read() });
    append_close_tag(&mut output, b"</div>\n", inner_depth);
    if input.has_avatar {
        open_div(&mut output, b"userpic_wrap", inner_depth);
        output.extend_from_slice(unsafe { input.avatar.read() });
        append_close_tag(&mut output, b"</div>\n", inner_depth);
    }
    append_close_tag(&mut output, b"</div>\n", input.depth);
    unsafe { write(context, output.as_ptr(), output.len()) };
}
