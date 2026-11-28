use std::ffi::c_void;

use super::action_fields::{boolean, number, raw, write_fields, ActionField, WriteFields};
use super::{append_string, borrow, Bytes};

const NANOS_IN_GRAM: i64 = 1_000_000_000;
#[repr(C)]
pub struct GramTransfer {
    amount: i64,
    peer_address: Bytes,
    transaction_id: Bytes,
    comment: Bytes,
    onramp_provider_name: Bytes,
    comment_encrypted: u8,
    out: u8,
}

#[repr(C)]
pub struct WalletTonConnectRequest {
    session_id: u64,
    expires: i64,
    topic: Bytes,
    trace_id: Bytes,
    accepted: u8,
    declined: u8,
}

#[repr(C)]
pub struct PaidMessagesRefunded {
    messages: i32,
    stars: i64,
}

#[repr(C)]
pub struct PaidMessagesPrice {
    stars: i32,
    broadcast_allowed: u8,
}

fn push_string(fields: &mut Vec<ActionField<'_>>, key: &'static [u8], value: &Bytes) {
    if value.size != 0 {
        let mut escaped = Vec::new();
        append_string(&mut escaped, unsafe { borrow(value.data, value.size) });
        fields.push((key, escaped.into()));
    }
}

#[no_mangle]
pub unsafe extern "C" fn desktop_export_json_gram_transfer(
    input: *const GramTransfer,
    write: WriteFields,
    context: *mut c_void,
) {
    let input = unsafe { &*input };
    let mut fields: Vec<ActionField<'_>> = Vec::with_capacity(8);
    fields.extend([
        (b"action" as &[u8], raw(br#""gram_transfer""#)),
        (b"amount_whole", number(input.amount / NANOS_IN_GRAM)),
        (b"amount_nano", number(input.amount % NANOS_IN_GRAM)),
    ]);
    push_string(&mut fields, b"peer_address", &input.peer_address);
    push_string(&mut fields, b"transaction_id", &input.transaction_id);
    fields.push((b"comment_encrypted", boolean(input.comment_encrypted)));
    let key: &[u8] = if input.comment_encrypted != 0 {
        b"encrypted_comment_base64"
    } else {
        b"comment"
    };
    push_string(&mut fields, key, &input.comment);
    if input.out == 0 {
        push_string(
            &mut fields,
            b"onramp_provider_name",
            &input.onramp_provider_name,
        );
    }
    write_fields(&fields, write, context);
}

#[no_mangle]
pub unsafe extern "C" fn desktop_export_json_ton_connect_request(
    input: *const WalletTonConnectRequest,
    write: WriteFields,
    context: *mut c_void,
) {
    let input = unsafe { &*input };
    let mut fields: Vec<ActionField<'_>> = Vec::with_capacity(7);
    fields.extend([
        (b"action" as &[u8], raw(br#""ton_connect_request""#)),
        (b"session_id", number(input.session_id)),
        (b"expires", number(input.expires)),
    ]);
    push_string(&mut fields, b"topic", &input.topic);
    push_string(&mut fields, b"trace_id", &input.trace_id);
    fields.extend([
        (b"accepted" as &[u8], boolean(input.accepted)),
        (b"declined", boolean(input.declined)),
    ]);
    write_fields(&fields, write, context);
}

#[no_mangle]
pub unsafe extern "C" fn desktop_export_json_paid_messages_refund(
    input: *const PaidMessagesRefunded,
    write: WriteFields,
    context: *mut c_void,
) {
    let input = unsafe { &*input };
    write_fields(
        &[
            (b"action", raw(br#""paid_messages_refund""#)),
            (b"messages_count", number(input.messages)),
            (b"stars_count", number(input.stars)),
        ],
        write,
        context,
    );
}

#[no_mangle]
pub unsafe extern "C" fn desktop_export_json_paid_messages_price_change(
    input: *const PaidMessagesPrice,
    write: WriteFields,
    context: *mut c_void,
) {
    let input = unsafe { &*input };
    write_fields(
        &[
            (b"action", raw(br#""paid_messages_price_change""#)),
            (b"price_stars", number(input.stars)),
            (
                b"is_broadcast_messages_allowed",
                boolean(input.broadcast_allowed),
            ),
        ],
        write,
        context,
    );
}
