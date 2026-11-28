use super::{append_escaped, Bytes, Write};
use std::ffi::c_void;

#[repr(C)]
pub struct PersonalRows {
    first_name: Bytes,
    last_name: Bytes,
    phone_number: Bytes,
    username: Bytes,
    bio: Bytes,
}

fn line(output: &mut Vec<u8>, depth: usize, text: &[u8]) {
    output.push(b'\n');
    output.resize(output.len() + depth, b' ');
    output.extend_from_slice(text);
    output.push(b'\n');
}

#[no_mangle]
pub unsafe extern "C" fn tg_export_html_personal_rows(
    input: PersonalRows,
    depth: usize,
    context: *mut c_void,
    write: Write,
) {
    let mut output = Vec::new();
    let names = [
        (b"First name".as_slice(), input.first_name),
        (b"Last name", input.last_name),
    ];
    let info = [
        (b"Phone number".as_slice(), input.phone_number),
        (b"Username", input.username),
    ];
    let bio = [(b"Bio".as_slice(), input.bio)];
    let groups = [
        (b"<div class=\"rows names\">".as_slice(), names.as_slice()),
        (b"<div class=\"rows info\">".as_slice(), info.as_slice()),
        (b"<div class=\"rows bio\">".as_slice(), bio.as_slice()),
    ];
    for (tag, rows) in groups {
        line(&mut output, depth, tag);
        for (label, value) in rows {
            let value = unsafe { value.read() };
            if value.is_empty() {
                continue;
            }
            line(&mut output, depth + 1, b"<div class=\"row\">");
            line(&mut output, depth + 2, b"<div class=\"label details\">");
            append_escaped(&mut output, label);
            line(&mut output, depth + 2, b"</div>");
            line(&mut output, depth + 2, b"<div class=\"value bold\">");
            append_escaped(&mut output, value);
            line(&mut output, depth + 2, b"</div>");
            line(&mut output, depth + 1, b"</div>");
        }
        line(&mut output, depth, b"</div>");
    }
    unsafe { write(context, output.as_ptr(), output.len()) };
}
