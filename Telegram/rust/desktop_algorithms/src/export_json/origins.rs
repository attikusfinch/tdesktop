use std::borrow::Cow;
use std::ffi::c_void;

use super::action_fields::{raw, write_fields, WriteFields};
use super::{append_string, borrow, Bytes};

#[repr(C)]
pub struct MessageOrigins {
    from: Bytes,
    from_id: Bytes,
    author: Bytes,
    forwarded_from: Bytes,
    forwarded_from_id: Bytes,
    saved_from: Bytes,
    reply_to_message_id: Bytes,
    reply_to_peer_id: Bytes,
    via_bot: Bytes,
}

#[no_mangle]
pub unsafe extern "C" fn desktop_export_json_message_origins(
    input: *const MessageOrigins,
    write: WriteFields,
    context: *mut c_void,
) {
    let input = unsafe { &*input };
    let mut fields = Vec::with_capacity(9);
    for (key, value, quoted) in [
        (b"from".as_slice(), &input.from, false),
        (b"from_id", &input.from_id, false),
        (b"author", &input.author, true),
        (b"forwarded_from", &input.forwarded_from, false),
        (b"forwarded_from_id", &input.forwarded_from_id, false),
        (b"saved_from", &input.saved_from, false),
        (b"reply_to_message_id", &input.reply_to_message_id, false),
        (b"reply_to_peer_id", &input.reply_to_peer_id, false),
        (b"via_bot", &input.via_bot, true),
    ] {
        if value.size == 0 {
            continue;
        }
        let value = unsafe { borrow(value.data, value.size) };
        let value = if quoted {
            let mut result = Vec::new();
            append_string(&mut result, value);
            Cow::Owned(result)
        } else {
            raw(value)
        };
        fields.push((key, value));
    }
    write_fields(&fields, write, context);
}
