use std::borrow::Cow;
use std::ffi::c_void;

use super::action_fields::{raw, write_fields, ActionField, WriteFields};
use super::{append_object, append_string, borrow, Bytes, Value};

#[repr(C)]
pub struct MessageSharedContact {
    first_name: Bytes,
    last_name: Bytes,
    phone_number: Bytes,
    vcard_path: Bytes,
    vcard_size: Bytes,
    depth: usize,
}

#[repr(C)]
pub struct MessageGeoPoint {
    latitude: Bytes,
    longitude: Bytes,
    ttl: Bytes,
    depth: usize,
}

#[repr(C)]
pub struct MessageVenue {
    title: Bytes,
    address: Bytes,
    latitude: Bytes,
    longitude: Bytes,
    depth: usize,
}

#[repr(C)]
pub struct MessageGame {
    title: Bytes,
    description: Bytes,
    link: Bytes,
}

#[repr(C)]
pub struct MessageInvoice {
    title: Bytes,
    description: Bytes,
    amount: Bytes,
    currency: Bytes,
    receipt_msg_id: Bytes,
    depth: usize,
}

fn bytes(value: &Bytes) -> &[u8] {
    unsafe { borrow(value.data, value.size) }
}

fn string(value: &[u8]) -> Cow<'static, [u8]> {
    let mut escaped = Vec::new();
    append_string(&mut escaped, value);
    Cow::Owned(escaped)
}

fn push_string(fields: &mut Vec<ActionField<'_>>, key: &'static [u8], value: &Bytes) {
    if value.size != 0 {
        fields.push((key, string(bytes(value))));
    }
}

fn location(depth: usize, latitude: &Bytes, longitude: &Bytes) -> Vec<u8> {
    let mut result = Vec::new();
    append_object(
        &mut result,
        depth,
        [
            (&b"latitude"[..], Value::Raw(bytes(latitude))),
            (b"longitude", Value::Raw(bytes(longitude))),
        ],
    );
    result
}

#[no_mangle]
pub unsafe extern "C" fn desktop_export_json_message_shared_contact(
    input: *const MessageSharedContact,
    write: WriteFields,
    context: *mut c_void,
) {
    let input = unsafe { &*input };
    let mut contact = Vec::new();
    append_object(
        &mut contact,
        input.depth,
        [
            (&b"first_name"[..], Value::String(bytes(&input.first_name))),
            (b"last_name", Value::String(bytes(&input.last_name))),
            (b"phone_number", Value::String(bytes(&input.phone_number))),
        ],
    );
    let mut fields = vec![(&b"contact_information"[..], Cow::Owned(contact))];
    push_string(&mut fields, b"contact_vcard", &input.vcard_path);
    let size = bytes(&input.vcard_size);
    if !size.is_empty() {
        fields.push((b"contact_vcard_file_size", raw(size)));
    }
    write_fields(&fields, write, context);
}

#[no_mangle]
pub unsafe extern "C" fn desktop_export_json_message_geo_point(
    input: *const MessageGeoPoint,
    write: WriteFields,
    context: *mut c_void,
) {
    let input = unsafe { &*input };
    let location = if input.latitude.size != 0 {
        Cow::Owned(location(input.depth, &input.latitude, &input.longitude))
    } else {
        raw(b"null")
    };
    let mut fields = vec![(&b"location_information"[..], location)];
    let ttl = bytes(&input.ttl);
    if !ttl.is_empty() {
        fields.push((b"live_location_period_seconds", raw(ttl)));
    }
    write_fields(&fields, write, context);
}

#[no_mangle]
pub unsafe extern "C" fn desktop_export_json_message_venue(
    input: *const MessageVenue,
    write: WriteFields,
    context: *mut c_void,
) {
    let input = unsafe { &*input };
    let mut fields = Vec::with_capacity(3);
    push_string(&mut fields, b"place_name", &input.title);
    push_string(&mut fields, b"address", &input.address);
    if input.latitude.size != 0 {
        fields.push((
            b"location_information",
            Cow::Owned(location(input.depth, &input.latitude, &input.longitude)),
        ));
    }
    write_fields(&fields, write, context);
}

#[no_mangle]
pub unsafe extern "C" fn desktop_export_json_message_game(
    input: *const MessageGame,
    write: WriteFields,
    context: *mut c_void,
) {
    let input = unsafe { &*input };
    let mut fields = Vec::with_capacity(3);
    push_string(&mut fields, b"game_title", &input.title);
    push_string(&mut fields, b"game_description", &input.description);
    push_string(&mut fields, b"game_link", &input.link);
    write_fields(&fields, write, context);
}

#[no_mangle]
pub unsafe extern "C" fn desktop_export_json_message_invoice(
    input: *const MessageInvoice,
    write: WriteFields,
    context: *mut c_void,
) {
    let input = unsafe { &*input };
    let mut invoice = Vec::new();
    append_object(
        &mut invoice,
        input.depth,
        [
            (&b"title"[..], Value::String(bytes(&input.title))),
            (b"description", Value::String(bytes(&input.description))),
            (b"amount", Value::Raw(bytes(&input.amount))),
            (b"currency", Value::String(bytes(&input.currency))),
            (
                b"receipt_message_id",
                Value::Raw(bytes(&input.receipt_msg_id)),
            ),
        ],
    );
    let fields = [(&b"invoice_information"[..], string(&invoice))];
    write_fields(&fields, write, context);
}
