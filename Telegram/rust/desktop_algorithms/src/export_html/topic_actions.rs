use super::{append_escaped, Bytes, Write};
use std::ffi::c_void;

#[repr(C)]
pub struct TopicEditInput {
    actor: Bytes,
    title: Bytes,
    icon_emoji_id: u64,
    has_icon: bool,
}

#[no_mangle]
pub unsafe extern "C" fn tg_export_html_topic_create(
    actor: Bytes,
    title: Bytes,
    context: *mut c_void,
    write: Write,
) {
    let mut result = unsafe { actor.read() }.to_vec();
    result.extend_from_slice(b" created topic &laquo;");
    append_escaped(&mut result, unsafe { title.read() });
    result.extend_from_slice(b"&raquo;");
    unsafe { write(context, result.as_ptr(), result.len()) };
}

#[no_mangle]
pub unsafe extern "C" fn tg_export_html_topic_edit(
    input: &TopicEditInput,
    context: *mut c_void,
    write: Write,
) {
    let mut result = unsafe { input.actor.read() }.to_vec();
    result.extend_from_slice(b" changed topic ");
    let title = unsafe { input.title.read() };
    if !title.is_empty() {
        result.extend_from_slice(b"title to &laquo;");
        append_escaped(&mut result, title);
        result.extend_from_slice(b"&raquo;");
    }
    if input.has_icon {
        if !title.is_empty() {
            result.push(b',');
        }
        result.extend_from_slice(b"icon to &laquo;");
        result.extend_from_slice(input.icon_emoji_id.to_string().as_bytes());
        result.extend_from_slice(b"&raquo;");
    }
    unsafe { write(context, result.as_ptr(), result.len()) };
}
