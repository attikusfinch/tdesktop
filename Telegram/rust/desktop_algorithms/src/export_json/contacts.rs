use std::ffi::c_void;

use super::{append_container, append_object, borrow, Bytes, Value, Write};

#[repr(C)]
pub struct SavedContact {
    user_id: Bytes,
    first_name: Bytes,
    last_name: Bytes,
    phone_number: Bytes,
    date: Bytes,
    date_unixtime: Bytes,
    has_details: u8,
}

#[repr(C)]
pub struct FrequentContact {
    id: Bytes,
    category: Bytes,
    peer_type: Bytes,
    name: Bytes,
    rating: Bytes,
}

fn bytes(value: &Bytes) -> &[u8] {
    unsafe { borrow(value.data, value.size) }
}

#[no_mangle]
pub unsafe extern "C" fn desktop_export_json_saved_contacts(
    contacts: *const SavedContact,
    count: usize,
    depth: usize,
    write: Write,
    context: *mut c_void,
) {
    let contacts = unsafe { borrow(contacts, count) };
    let mut output = Vec::new();
    append_container(&mut output, depth, *b"[]", contacts, |output, contact| {
        let fields: [(&[u8], Value<'_>); 6] = [
            (b"user_id", Value::Raw(bytes(&contact.user_id))),
            (b"first_name", Value::String(bytes(&contact.first_name))),
            (b"last_name", Value::String(bytes(&contact.last_name))),
            (b"phone_number", Value::String(bytes(&contact.phone_number))),
            (b"date", Value::String(bytes(&contact.date))),
            (
                b"date_unixtime",
                Value::String(bytes(&contact.date_unixtime)),
            ),
        ];
        let fields = if contact.has_details != 0 {
            &fields[..]
        } else {
            &fields[4..]
        };
        append_object(output, depth + 1, fields.iter().copied());
    });
    write(context, output.as_ptr(), output.len());
}

#[no_mangle]
pub unsafe extern "C" fn desktop_export_json_frequent_contacts(
    contacts: *const FrequentContact,
    count: usize,
    depth: usize,
    write: Write,
    context: *mut c_void,
) {
    let contacts = unsafe { borrow(contacts, count) };
    let mut output = Vec::new();
    append_container(&mut output, depth, *b"[]", contacts, |output, contact| {
        let name = bytes(&contact.name);
        let name = if name.is_empty() {
            Value::Raw(b"null")
        } else {
            Value::String(name)
        };
        let fields: [(&[u8], Value<'_>); 5] = [
            (b"id", Value::Raw(bytes(&contact.id))),
            (b"category", Value::String(bytes(&contact.category))),
            (b"type", Value::String(bytes(&contact.peer_type))),
            (b"name", name),
            (b"rating", Value::Raw(bytes(&contact.rating))),
        ];
        append_object(output, depth + 1, fields);
    });
    write(context, output.as_ptr(), output.len());
}
