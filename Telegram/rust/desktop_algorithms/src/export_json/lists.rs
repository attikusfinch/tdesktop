use std::ffi::c_void;

use super::{append_container, append_object, borrow, Bytes, Value, Write};

#[repr(C)]
pub struct ListItem {
    content: Bytes,
    num: Bytes,
    item_type: Bytes,
    value: i32,
    task_state: u8,
    has_blocks: u8,
    has_value: u8,
}

unsafe fn optional_string(bytes: &Bytes) -> Value<'_> {
    if bytes.data.is_null() {
        Value::Raw(b"")
    } else {
        Value::String(unsafe { borrow(bytes.data, bytes.size) })
    }
}

#[no_mangle]
pub unsafe extern "C" fn desktop_export_json_list_items(
    items: *const ListItem,
    count: usize,
    depth: usize,
    write: Write,
    context: *mut c_void,
) {
    if count == 0 {
        write(context, b"[]".as_ptr(), 2);
        return;
    }
    let items = unsafe { borrow(items, count) };
    let mut output = Vec::new();
    append_container(&mut output, depth, *b"[]", items, |output, item| {
        const TASK_STATES: [&[u8]; 3] = [b"none", b"unchecked", b"checked"];
        let content_key: &[u8] = if item.has_blocks != 0 {
            b"blocks"
        } else {
            b"text"
        };
        let content = unsafe { borrow(item.content.data, item.content.size) };
        let value = (item.has_value != 0).then(|| item.value.to_string());
        let fields: [(&[u8], Value<'_>); 6] = [
            (
                b"task_state",
                Value::String(TASK_STATES[usize::from(item.task_state)]),
            ),
            (b"content", Value::String(content_key)),
            (content_key, Value::Raw(content)),
            (b"num", unsafe { optional_string(&item.num) }),
            (
                b"value",
                Value::Raw(value.as_deref().unwrap_or_default().as_bytes()),
            ),
            (b"item_type", unsafe { optional_string(&item.item_type) }),
        ];
        append_object(output, depth + 1, fields);
    });
    write(context, output.as_ptr(), output.len());
}
