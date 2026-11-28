use std::ffi::c_void;

use super::action_fields::{boolean, number, raw, write_fields, ActionField, WriteFields};
use super::{append_string, borrow, Bytes};

#[repr(C)]
pub struct PaymentSent {
    amount: u64,
    currency: Bytes,
    reply_to_peer_id: Bytes,
    reply_to_msg_id: i32,
    recurring_used: u8,
    recurring_init: u8,
}

#[repr(C)]
pub struct PaymentRefunded {
    amount: u64,
    currency: Bytes,
    peer_name: Bytes,
    peer_id: Bytes,
    charge_id: Bytes,
}

#[repr(C)]
pub struct GiftPremium {
    cost: Bytes,
    days: i32,
}

#[repr(C)]
pub struct GiftCode {
    code: Bytes,
    boost_peer_id: Bytes,
    days: i32,
    unclaimed: u8,
    via_giveaway: u8,
}

#[repr(C)]
pub struct GiftCredits {
    cost: Bytes,
    whole: i64,
    nano: i64,
    ton: u8,
    has_amount: u8,
}

#[repr(C)]
pub struct PrizeStars {
    peer_id: Bytes,
    peer_name: Bytes,
    amount: u64,
    transaction_id: Bytes,
    giveaway_msg_id: i32,
    is_unclaimed: u8,
}

#[repr(C)]
pub struct GiveawayServiceResults {
    winners: i32,
    unclaimed: i32,
    credits: u8,
}

fn bytes(value: &Bytes) -> &[u8] {
    unsafe { borrow(value.data, value.size) }
}

fn push_string(fields: &mut Vec<ActionField<'_>>, key: &'static [u8], value: &Bytes) {
    if value.size != 0 {
        let mut escaped = Vec::new();
        append_string(&mut escaped, bytes(value));
        fields.push((key, escaped.into()));
    }
}

fn push_raw<'a>(fields: &mut Vec<ActionField<'a>>, key: &'static [u8], value: &'a Bytes) {
    if value.size != 0 {
        fields.push((key, raw(bytes(value))));
    }
}

fn payment_fields<'a>(
    action: &'static [u8],
    amount: u64,
    currency: &Bytes,
) -> Vec<ActionField<'a>> {
    let mut fields = Vec::with_capacity(6);
    fields.extend([
        (b"action" as &[u8], raw(action)),
        (b"amount", number(amount)),
    ]);
    push_string(&mut fields, b"currency", currency);
    fields
}

#[no_mangle]
pub unsafe extern "C" fn desktop_export_json_payment_sent(
    input: *const PaymentSent,
    write: WriteFields,
    context: *mut c_void,
) {
    let input = unsafe { &*input };
    let mut fields = payment_fields(br#""send_payment""#, input.amount, &input.currency);
    if input.reply_to_msg_id != 0 {
        fields.push((b"invoice_message_id", number(input.reply_to_msg_id)));
        push_raw(&mut fields, b"reply_to_peer_id", &input.reply_to_peer_id);
    }
    if input.recurring_used != 0 {
        fields.push((b"recurring", raw(br#""used""#)));
    } else if input.recurring_init != 0 {
        fields.push((b"recurring", raw(br#""init""#)));
    }
    write_fields(&fields, write, context);
}

#[no_mangle]
pub unsafe extern "C" fn desktop_export_json_payment_refunded(
    input: *const PaymentRefunded,
    write: WriteFields,
    context: *mut c_void,
) {
    let input = unsafe { &*input };
    let mut fields = payment_fields(br#""refunded_payment""#, input.amount, &input.currency);
    fields.extend([
        (b"peer_name" as &[u8], raw(bytes(&input.peer_name))),
        (b"peer_id", raw(bytes(&input.peer_id))),
    ]);
    push_string(&mut fields, b"charge_id", &input.charge_id);
    write_fields(&fields, write, context);
}

#[no_mangle]
pub unsafe extern "C" fn desktop_export_json_gift_premium(
    input: *const GiftPremium,
    write: WriteFields,
    context: *mut c_void,
) {
    let input = unsafe { &*input };
    let mut fields = Vec::with_capacity(3);
    fields.push((b"action" as &[u8], raw(br#""send_premium_gift""#)));
    push_string(&mut fields, b"cost", &input.cost);
    if input.days != 0 {
        fields.push((b"days", number(input.days)));
    }
    write_fields(&fields, write, context);
}

#[no_mangle]
pub unsafe extern "C" fn desktop_export_json_gift_code(
    input: *const GiftCode,
    write: WriteFields,
    context: *mut c_void,
) {
    let input = unsafe { &*input };
    let mut fields = Vec::with_capacity(6);
    fields.push((b"action" as &[u8], raw(br#""gift_code_prize""#)));
    push_string(&mut fields, b"gift_code", &input.code);
    push_raw(&mut fields, b"boost_peer_id", &input.boost_peer_id);
    fields.extend([
        (b"days" as &[u8], number(input.days)),
        (b"unclaimed", boolean(input.unclaimed)),
        (b"via_giveaway", boolean(input.via_giveaway)),
    ]);
    write_fields(&fields, write, context);
}

#[no_mangle]
pub unsafe extern "C" fn desktop_export_json_gift_credits(
    input: *const GiftCredits,
    write: WriteFields,
    context: *mut c_void,
) {
    let input = unsafe { &*input };
    let action: &[u8] = if input.ton != 0 {
        br#""send_ton_gift""#
    } else {
        br#""send_stars_gift""#
    };
    let mut fields = Vec::with_capacity(4);
    fields.push((b"action" as &[u8], raw(action)));
    push_string(&mut fields, b"cost", &input.cost);
    if input.has_amount != 0 {
        fields.extend([
            (b"amount_whole" as &[u8], number(input.whole)),
            (b"amount_nano", number(input.nano)),
        ]);
    }
    write_fields(&fields, write, context);
}

#[no_mangle]
pub unsafe extern "C" fn desktop_export_json_prize_stars(
    input: *const PrizeStars,
    write: WriteFields,
    context: *mut c_void,
) {
    let input = unsafe { &*input };
    let mut fields = Vec::with_capacity(7);
    fields.extend([
        (b"action" as &[u8], raw(br#""stars_prize""#)),
        (b"boost_peer_id", raw(bytes(&input.peer_id))),
        (b"boost_peer_name", raw(bytes(&input.peer_name))),
        (b"stars", number(input.amount)),
        (b"is_unclaimed", boolean(input.is_unclaimed)),
        (b"giveaway_msg_id", number(input.giveaway_msg_id)),
    ]);
    push_string(&mut fields, b"transaction_id", &input.transaction_id);
    write_fields(&fields, write, context);
}

#[no_mangle]
pub unsafe extern "C" fn desktop_export_json_giveaway_service_results(
    input: *const GiveawayServiceResults,
    write: WriteFields,
    context: *mut c_void,
) {
    let input = unsafe { &*input };
    write_fields(
        &[
            (b"action", raw(br#""giveaway_results""#)),
            (b"winners", number(input.winners)),
            (b"unclaimed", number(input.unclaimed)),
            (b"stars", boolean(input.credits)),
        ],
        write,
        context,
    );
}
