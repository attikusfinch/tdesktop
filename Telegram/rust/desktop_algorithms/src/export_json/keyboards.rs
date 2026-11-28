use super::{append_container, append_object, borrow, Bytes, Value, Write};
use std::ffi::c_void;

#[repr(C)]
pub struct KeyboardButton {
    kind: Bytes,
    text: Bytes,
    data: Bytes,
    forward_text: Bytes,
    button_id: i64,
    is_callback: u8,
}

fn optional_string(bytes: &Bytes) -> Value<'_> {
    if bytes.size == 0 {
        Value::Raw(b"")
    } else {
        Value::String(unsafe { borrow(bytes.data, bytes.size) })
    }
}

fn append_button(output: &mut Vec<u8>, depth: usize, button: &KeyboardButton) {
    let kind = unsafe { borrow(button.kind.data, button.kind.size) };
    let (base64, data) = if button.is_callback != 0 && button.data.size != 0 {
        (optional_string(&button.data), Value::String(b""))
    } else {
        (Value::Raw(b""), optional_string(&button.data))
    };
    let id;
    let button_id = if button.button_id == 0 {
        Value::Raw(b"")
    } else {
        id = button.button_id.to_string();
        Value::Raw(id.as_bytes())
    };
    let fields: [(&[u8], Value<'_>); 6] = [
        (b"type", Value::String(kind)),
        (b"text", optional_string(&button.text)),
        (b"dataBase64", base64),
        (b"data", data),
        (b"forward_text", optional_string(&button.forward_text)),
        (b"button_id", button_id),
    ];
    append_object(output, depth, fields);
}

#[no_mangle]
pub unsafe extern "C" fn desktop_export_json_keyboard_rows(
    row_sizes: *const usize,
    row_count: usize,
    buttons: *const KeyboardButton,
    button_count: usize,
    depth: usize,
    write: Write,
    context: *mut c_void,
) {
    let row_sizes = unsafe { borrow(row_sizes, row_count) };
    let mut remaining = unsafe { borrow(buttons, button_count) };
    let mut output = Vec::new();
    append_container(&mut output, depth, *b"[]", row_sizes, |output, &size| {
        let (row, rest) = remaining.split_at(size);
        remaining = rest;
        append_container(output, depth + 1, *b"[]", row, |output, button| {
            append_button(output, depth + 2, button);
        });
    });
    write(context, output.as_ptr(), output.len());
}
