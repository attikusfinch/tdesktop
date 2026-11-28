use std::ffi::c_void;

use super::action_fields::{number, raw, write_fields, WriteFields};
use super::{append_string, borrow, Bytes};

#[repr(C)]
pub struct TopicEdit {
    title: Bytes,
    icon_emoji_id: u64,
    has_icon: u8,
}

#[no_mangle]
pub unsafe extern "C" fn desktop_export_json_topic_create(
    title: Bytes,
    write: WriteFields,
    context: *mut c_void,
) {
    let mut fields = vec![(b"action".as_slice(), raw(br#""topic_created""#))];
    if title.size != 0 {
        let mut quoted = Vec::new();
        append_string(&mut quoted, unsafe { borrow(title.data, title.size) });
        fields.push((b"title", quoted.into()));
    }
    write_fields(&fields, write, context);
}

#[no_mangle]
pub unsafe extern "C" fn desktop_export_json_topic_edit(
    input: *const TopicEdit,
    write: WriteFields,
    context: *mut c_void,
) {
    let input = unsafe { &*input };
    let mut fields = vec![(b"action".as_slice(), raw(br#""topic_edit""#))];
    if input.title.size != 0 {
        let mut quoted = Vec::new();
        append_string(&mut quoted, unsafe {
            borrow(input.title.data, input.title.size)
        });
        fields.push((b"new_title", quoted.into()));
    }
    if input.has_icon != 0 {
        fields.push((b"new_icon_emoji_id", number(input.icon_emoji_id)));
    }
    write_fields(&fields, write, context);
}
