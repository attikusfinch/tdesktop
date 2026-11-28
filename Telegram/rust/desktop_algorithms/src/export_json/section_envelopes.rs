use std::ffi::c_void;

use super::{append_string, borrow, item_start, object_key, Bytes, Write};

#[no_mangle]
pub unsafe extern "C" fn desktop_export_json_section_start(
    name: Bytes,
    about: Bytes,
    depth: usize,
    had_item: u8,
    streamed: u8,
    write: Write,
    context: *mut c_void,
) {
    let mut output = Vec::new();
    item_start(&mut output, depth, had_item != 0);
    object_key(&mut output, unsafe { borrow(name.data, name.size) });
    output.push(b'{');
    item_start(&mut output, depth + 1, false);
    object_key(&mut output, b"about");
    append_string(&mut output, unsafe { borrow(about.data, about.size) });
    item_start(&mut output, depth + 1, true);
    object_key(&mut output, b"list");
    if streamed != 0 {
        output.push(b'[');
    }
    write(context, output.as_ptr(), output.len());
}
