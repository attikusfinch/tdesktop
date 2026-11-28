use std::borrow::Cow;
use std::ffi::c_void;

use super::{append_string, borrow, Bytes, Field};

#[repr(C)]
pub struct ActionPrice {
    whole: i64,
    nano: i64,
    ton: u8,
}

#[repr(C)]
pub struct StarGiftAction {
    price: ActionPrice,
    gift_id: u64,
    stars: i64,
    expires: i64,
    limited: u8,
    anonymous: u8,
    offer: u8,
    outcome: u8,
    expired: u8,
    accepted: u8,
    declined: u8,
}

#[repr(C)]
pub struct SuggestedPostApproval {
    price: ActionPrice,
    comment: Bytes,
    scheduled_date: i64,
    rejected: u8,
}

type WriteFields = extern "C" fn(*mut c_void, *const Field, usize);
type ActionField<'a> = (&'static [u8], Cow<'a, [u8]>);

fn borrowed(value: &[u8]) -> Bytes {
    Bytes {
        data: value.as_ptr(),
        size: value.len(),
    }
}

fn write_fields(fields: &[ActionField<'_>], write: WriteFields, context: *mut c_void) {
    let fields: Vec<_> = fields
        .iter()
        .map(|(key, value)| Field {
            key: borrowed(key),
            value: borrowed(value),
        })
        .collect();
    write(context, fields.as_ptr(), fields.len());
}

fn raw(value: &[u8]) -> Cow<'_, [u8]> {
    Cow::Borrowed(value)
}

fn boolean(value: u8) -> Cow<'static, [u8]> {
    raw(if value != 0 { b"true" } else { b"false" })
}

fn number(value: impl ToString) -> Cow<'static, [u8]> {
    Cow::Owned(value.to_string().into_bytes())
}

fn price_fields(price: &ActionPrice) -> [ActionField<'static>; 3] {
    [
        (
            b"price_amount_whole",
            Cow::Owned(format!("\"{}\"", price.whole).into_bytes()),
        ),
        (
            b"price_amount_nano",
            Cow::Owned(format!("\"{}\"", price.nano).into_bytes()),
        ),
        (
            b"price_currency",
            raw(if price.ton != 0 {
                br#""TON""#
            } else {
                br#""Stars""#
            }),
        ),
    ]
}

#[no_mangle]
pub unsafe extern "C" fn desktop_export_json_star_gift_action(
    input: *const StarGiftAction,
    write: WriteFields,
    context: *mut c_void,
) {
    let input = unsafe { &*input };
    let action: &[u8] = if input.offer == 0 {
        br#""send_star_gift""#
    } else if input.outcome != 0 {
        br#""star_gift_purchase_offer_declined""#
    } else {
        br#""star_gift_purchase_offer""#
    };
    let mut fields: Vec<ActionField<'_>> = Vec::with_capacity(8);
    fields.extend([
        (b"action" as &[u8], raw(action)),
        (b"gift_id", number(input.gift_id)),
    ]);
    if input.offer == 0 {
        fields.extend([
            (b"stars" as &[u8], number(input.stars)),
            (b"is_limited", boolean(input.limited)),
            (b"is_anonymous", boolean(input.anonymous)),
        ]);
    } else {
        fields.extend(price_fields(&input.price));
        if input.outcome != 0 {
            fields.push((b"expired", boolean(input.expired)));
        } else {
            fields.extend([
                (b"expires" as &[u8], number(input.expires)),
                (b"accepted", boolean(input.accepted)),
                (b"declined", boolean(input.declined)),
            ]);
        }
    }
    write_fields(&fields, write, context);
}

#[no_mangle]
pub unsafe extern "C" fn desktop_export_json_suggested_post_approval(
    input: *const SuggestedPostApproval,
    write: WriteFields,
    context: *mut c_void,
) {
    let input = unsafe { &*input };
    let mut fields: Vec<ActionField<'_>> = Vec::with_capacity(5);
    fields.push((b"action", raw(br#""process_suggested_post""#)));
    if input.rejected != 0 {
        fields.push((b"rejected", raw(b"true")));
        let comment = unsafe { borrow(input.comment.data, input.comment.size) };
        if !comment.is_empty() {
            let mut escaped = Vec::new();
            append_string(&mut escaped, comment);
            fields.push((b"comment", Cow::Owned(escaped)));
        }
    } else {
        fields.extend(price_fields(&input.price));
        fields.push((b"scheduled_date", number(input.scheduled_date)));
    }
    write_fields(&fields, write, context);
}

#[no_mangle]
pub unsafe extern "C" fn desktop_export_json_suggested_post_success(
    price: *const ActionPrice,
    write: WriteFields,
    context: *mut c_void,
) {
    let [whole, nano, currency] = price_fields(unsafe { &*price });
    write_fields(
        &[
            (b"action", raw(br#""suggested_post_success""#)),
            whole,
            nano,
            currency,
        ],
        write,
        context,
    );
}

#[no_mangle]
pub extern "C" fn desktop_export_json_suggested_post_refund(
    payer_initiated: u8,
    write: WriteFields,
    context: *mut c_void,
) {
    write_fields(
        &[
            (b"action", raw(br#""suggested_post_refund""#)),
            (b"user_initiated", boolean(payer_initiated)),
        ],
        write,
        context,
    );
}
