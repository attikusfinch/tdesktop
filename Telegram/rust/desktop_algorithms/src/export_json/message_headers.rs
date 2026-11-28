use std::borrow::Cow;
use std::ffi::c_void;

use super::action_fields::{raw, write_fields, ActionField, WriteFields};
use super::{append_string, borrow, Bytes};

#[repr(C)]
pub struct JsonMessageHeader {
    id: Bytes,
    date: Bytes,
    date_unixtime: Bytes,
    edited: Bytes,
    edited_unixtime: Bytes,
    unsupported: u8,
    service: u8,
    has_edited: u8,
}

fn quoted(value: &Bytes) -> Cow<'static, [u8]> {
    let mut output = Vec::new();
    append_string(&mut output, unsafe { borrow(value.data, value.size) });
    Cow::Owned(output)
}

#[no_mangle]
pub unsafe extern "C" fn desktop_export_json_message_header(
    input: *const JsonMessageHeader,
    write: WriteFields,
    context: *mut c_void,
) {
    let input = unsafe { &*input };
    let id = unsafe { borrow(input.id.data, input.id.size) };
    let kind: &[u8] = if input.unsupported != 0 {
        br#""unsupported""#
    } else if input.service != 0 {
        br#""service""#
    } else {
        br#""message""#
    };
    let mut fields: Vec<ActionField<'_>> = Vec::with_capacity(6);
    fields.push((b"id", raw(id)));
    fields.push((b"type", raw(kind)));
    if input.unsupported == 0 {
        fields.push((b"date", quoted(&input.date)));
        fields.push((b"date_unixtime", quoted(&input.date_unixtime)));
        if input.has_edited != 0 {
            fields.push((b"edited", quoted(&input.edited)));
            fields.push((b"edited_unixtime", quoted(&input.edited_unixtime)));
        }
    }
    write_fields(&fields, write, context);
}
