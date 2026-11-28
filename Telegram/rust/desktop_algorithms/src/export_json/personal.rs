use super::{append_object, borrow, item_start, object_key, Bytes, Value, Write};
use std::ffi::c_void;

#[repr(C)]
pub struct PersonalInfo {
    user_id: u64,
    first_name: Bytes,
    last_name: Bytes,
    phone_number: Bytes,
    username: Bytes,
    bio: Bytes,
}

#[no_mangle]
pub unsafe extern "C" fn desktop_export_json_personal(
    input: PersonalInfo,
    depth: usize,
    had_item: bool,
    write: Write,
    context: *mut c_void,
) {
    let string = |bytes: Bytes| unsafe { borrow(bytes.data, bytes.size) };
    let optional = |bytes| {
        let value = string(bytes);
        if value.is_empty() {
            Value::Raw(b"")
        } else {
            Value::String(value)
        }
    };
    let user_id = input.user_id.to_string();
    let fields: [(&[u8], Value<'_>); 6] = [
        (b"user_id", Value::Raw(user_id.as_bytes())),
        (b"first_name", Value::String(string(input.first_name))),
        (b"last_name", Value::String(string(input.last_name))),
        (b"phone_number", Value::String(string(input.phone_number))),
        (b"username", optional(input.username)),
        (b"bio", optional(input.bio)),
    ];
    let mut output = Vec::new();
    item_start(&mut output, depth, had_item);
    object_key(&mut output, b"personal_information");
    append_object(&mut output, depth, fields);
    write(context, output.as_ptr(), output.len());
}
