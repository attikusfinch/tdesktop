use super::{append_string, borrow, item_start, object_key, Bytes, Write};
use std::ffi::c_void;

#[repr(C)]
pub struct DialogHeader {
    name: Bytes,
    id: u64,
    dialog_type: i32,
}

#[no_mangle]
pub unsafe extern "C" fn desktop_export_json_dialog_header(
    input: *const DialogHeader,
    depth: usize,
    single_peer: u8,
    had_item: u8,
    write: Write,
    context: *mut c_void,
) {
    let input = unsafe { &*input };
    let (kind, include_name): (&[u8], bool) = match input.dialog_type {
        0 => (b"", true),
        1 => (b"saved_messages", false),
        2 => (b"replies", false),
        3 => (b"verification_codes", false),
        4 => (b"personal_chat", true),
        5 => (b"bot_chat", true),
        6 => (b"private_group", true),
        7 => (b"private_supergroup", true),
        8 => (b"public_supergroup", true),
        9 => (b"private_channel", true),
        10 => (b"public_channel", true),
        _ => unreachable!(),
    };

    let mut output = Vec::new();
    if single_peer == 0 {
        item_start(&mut output, depth, had_item != 0);
    }
    output.push(b'{');

    let depth = depth + 1;
    if include_name {
        item_start(&mut output, depth, false);
        object_key(&mut output, b"name");
        append_nullable_string(&mut output, unsafe {
            borrow(input.name.data, input.name.size)
        });
    }
    item_start(&mut output, depth, include_name);
    object_key(&mut output, b"type");
    append_nullable_string(&mut output, kind);
    item_start(&mut output, depth, true);
    object_key(&mut output, b"id");
    output.extend_from_slice(input.id.to_string().as_bytes());
    item_start(&mut output, depth, true);
    object_key(&mut output, b"messages");
    output.push(b'[');

    write(context, output.as_ptr(), output.len());
}

fn append_nullable_string(output: &mut Vec<u8>, value: &[u8]) {
    if value.is_empty() {
        output.extend_from_slice(b"null");
    } else {
        append_string(output, value);
    }
}
