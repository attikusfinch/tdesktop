use super::history_calendar::{append_time, HistoryCalendarTime};
use super::{append_close_tag, append_escaped, append_open_tag, open_div, Bytes, Write};
use std::ffi::c_void;

#[repr(C)]
pub struct MessageHeaderInput {
    date_title: Bytes,
    time: HistoryCalendarTime,
    sender_name: Bytes,
    escaped_via: Bytes,
    depth: usize,
    show_sender: bool,
}

#[repr(C)]
pub struct ForwardedHeaderInput {
    sender_name: Bytes,
    escaped_via: Bytes,
    date_title: Bytes,
    date_text: Bytes,
    depth: usize,
}

#[repr(C)]
pub struct MessageReplyInput {
    link_html: Bytes,
    depth: usize,
    another_chat: bool,
}

fn append_sender(output: &mut Vec<u8>, name: &[u8], escaped_via: &[u8], depth: usize) {
    open_div(output, b"from_name", depth);
    append_escaped(output, name);
    if !escaped_via.is_empty() {
        output.extend_from_slice(b" via @");
        output.extend_from_slice(escaped_via);
    }
}

#[no_mangle]
pub unsafe extern "C" fn tg_export_html_message_header(
    input: &MessageHeaderInput,
    context: *mut c_void,
    write: Write,
) {
    let mut output = Vec::new();
    append_open_tag(
        &mut output,
        b"div",
        [
            (b"class".as_slice(), b"pull_right date details".as_slice()),
            (b"title", unsafe { input.date_title.read() }),
        ],
        input.depth,
        true,
        false,
    );
    append_time(&mut output, &input.time);
    append_close_tag(&mut output, b"</div>\n", input.depth);
    if input.show_sender {
        append_sender(
            &mut output,
            unsafe { input.sender_name.read() },
            unsafe { input.escaped_via.read() },
            input.depth,
        );
        append_close_tag(&mut output, b"</div>\n", input.depth);
    }
    unsafe { write(context, output.as_ptr(), output.len()) };
}

#[no_mangle]
pub unsafe extern "C" fn tg_export_html_forwarded_header(
    input: &ForwardedHeaderInput,
    context: *mut c_void,
    write: Write,
) {
    let mut output = Vec::new();
    append_sender(
        &mut output,
        unsafe { input.sender_name.read() },
        unsafe { input.escaped_via.read() },
        input.depth,
    );
    append_open_tag(
        &mut output,
        b"span",
        [
            (b"class".as_slice(), b"date details".as_slice()),
            (b"title", unsafe { input.date_title.read() }),
        ],
        input.depth + 1,
        false,
        false,
    );
    output.push(b' ');
    output.extend_from_slice(unsafe { input.date_text.read() });
    output.extend_from_slice(b"</span>");
    append_close_tag(&mut output, b"</div>\n", input.depth);
    unsafe { write(context, output.as_ptr(), output.len()) };
}

#[no_mangle]
pub unsafe extern "C" fn tg_export_html_message_reply(
    input: &MessageReplyInput,
    context: *mut c_void,
    write: Write,
) {
    let mut output = Vec::new();
    open_div(&mut output, b"reply_to details", input.depth);
    output.extend_from_slice(b"In reply to ");
    if input.another_chat {
        output.extend_from_slice(b"a message in another chat");
    } else {
        output.extend_from_slice(unsafe { input.link_html.read() });
    }
    append_close_tag(&mut output, b"</div>\n", input.depth);
    unsafe { write(context, output.as_ptr(), output.len()) };
}
