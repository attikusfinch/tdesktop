use std::ffi::c_void;

use super::action_fields::{number, raw, write_fields, ActionField, WriteFields};
use super::{append_container, append_string, borrow, Bytes};

#[repr(C)]
pub struct BotAllowed {
    app_id: u64,
    app: Bytes,
    domain: Bytes,
    attach_menu: u8,
    from_request: u8,
}

#[no_mangle]
pub unsafe extern "C" fn desktop_export_json_bot_allowed(
    input: *const BotAllowed,
    write: WriteFields,
    context: *mut c_void,
) {
    let input = unsafe { &*input };
    let mut fields: Vec<ActionField<'_>> = Vec::with_capacity(3);
    let action: &[u8] = if input.attach_menu != 0 {
        br#""attach_menu_bot_allowed""#
    } else if input.from_request != 0 {
        br#""web_app_bot_allowed""#
    } else {
        br#""allow_sending_messages""#
    };
    fields.push((b"action", raw(action)));
    if input.attach_menu == 0 && input.from_request == 0 {
        let (key, value): (&[u8], &Bytes) = if input.app_id != 0 {
            fields.push((b"reason_app_id", number(input.app_id)));
            (b"reason_app_name", &input.app)
        } else {
            (b"reason_domain", &input.domain)
        };
        if value.size != 0 {
            let mut quoted = Vec::new();
            append_string(&mut quoted, unsafe { borrow(value.data, value.size) });
            fields.push((key, quoted.into()));
        }
    }
    write_fields(&fields, write, context);
}

#[no_mangle]
pub unsafe extern "C" fn desktop_export_json_secure_values_sent(
    types: *const i32,
    count: usize,
    depth: usize,
    write: WriteFields,
    context: *mut c_void,
) {
    let types = unsafe { borrow(types, count) };
    let mut values = Vec::new();
    append_container(&mut values, depth, *b"[]", types, |output, &kind| {
        let label: &[u8] = match kind {
            0 => b"personal_details",
            1 => b"passport",
            2 => b"driver_license",
            3 => b"identity_card",
            4 => b"internal_passport",
            5 => b"address_information",
            6 => b"utility_bill",
            7 => b"bank_statement",
            8 => b"rental_agreement",
            9 => b"passport_registration",
            10 => b"temporary_registration",
            11 => b"phone_number",
            12 => b"email",
            _ => b"",
        };
        append_string(output, label);
    });
    write_fields(
        &[
            (b"action", raw(br#""send_passport_values""#)),
            (b"values", values.into()),
        ],
        write,
        context,
    );
}
