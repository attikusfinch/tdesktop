use std::ffi::c_void;

use super::{Bytes, Write};

#[repr(C)]
pub struct ReplyActionInput {
    from: Bytes,
    reply: Bytes,
    score: i32,
    is_score: bool,
}

#[no_mangle]
pub unsafe extern "C" fn tg_export_html_reply_action(
    input: &ReplyActionInput,
    context: *mut c_void,
    write: Write,
) {
    let mut output = unsafe { input.from.read() }.to_vec();
    if input.is_score {
        output.extend_from_slice(b" scored ");
        output.extend_from_slice(input.score.to_string().as_bytes());
        output.extend_from_slice(b" in ");
    } else {
        output.extend_from_slice(b" pinned ");
    }
    output.extend_from_slice(unsafe { input.reply.read() });
    unsafe { write(context, output.as_ptr(), output.len()) };
}
