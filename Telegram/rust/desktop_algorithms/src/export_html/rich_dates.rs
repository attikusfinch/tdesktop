use super::{append_escaped, append_open_tag, Bytes, Write};
use std::ffi::c_void;

#[repr(C)]
pub struct RichAuthorDate {
    datetime: Bytes,
    label: Bytes,
    date: i64,
}

#[no_mangle]
pub unsafe extern "C" fn tg_export_html_rich_author_date(
    input: &RichAuthorDate,
    context: *mut c_void,
    write: Write,
) {
    let datetime = unsafe { input.datetime.read() };
    let label = unsafe { input.label.read() };
    let date = input.date.to_string();
    let mut output = Vec::with_capacity(64 + date.len() + datetime.len() + label.len());
    output.extend_from_slice(b" \xE2\x80\xA2 ");
    append_open_tag(
        &mut output,
        b"time",
        [
            (b"data-date".as_slice(), date.as_bytes()),
            (b"datetime", datetime),
            (b"dir", b"ltr"),
        ],
        0,
        false,
        false,
    );
    append_escaped(&mut output, label);
    output.extend_from_slice(b"</time>");
    unsafe { write(context, output.as_ptr(), output.len()) };
}
