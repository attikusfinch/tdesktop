use super::{append_close_tag, append_open_tag, open_div, Bytes, Write};
use std::ffi::c_void;

#[no_mangle]
pub unsafe extern "C" fn tg_export_html_open_page_shell(
    stylesheet: Bytes,
    script: Bytes,
    context: *mut c_void,
    write: Write,
) {
    let stylesheet = unsafe { stylesheet.read() };
    let script = unsafe { script.read() };
    let mut output = b"<!DOCTYPE html>\n<html>\n\n <head>\n\
        \n  <meta charset=\"utf-8\"/>\n<title>Exported Data</title>\
        \n  <meta content=\"width=device-width, initial-scale=1.0\" name=\"viewport\"/>\n"
        .to_vec();
    append_open_tag(
        &mut output,
        b"link",
        [(b"href".as_slice(), stylesheet), (b"rel", b"stylesheet")],
        2,
        true,
        true,
    );
    append_open_tag(
        &mut output,
        b"script",
        [(b"src".as_slice(), script), (b"type", b"text/javascript")],
        2,
        true,
        false,
    );
    append_close_tag(&mut output, b"</script>\n", 2);
    append_close_tag(&mut output, b"</head>\n", 1);
    output.extend_from_slice(b"\n <body onload=\"CheckLocation();\">\n");
    open_div(&mut output, b"page_wrap", 2);
    unsafe { write(context, output.as_ptr(), output.len()) };
}
