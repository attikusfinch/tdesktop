use super::{append_escaped, Bytes, Write};
use std::ffi::c_void;

#[repr(C)]
pub struct PaidMessagesRefundedInput {
    peer: Bytes,
    stars: Bytes,
    messages: Bytes,
    out: bool,
}

#[repr(C)]
pub struct PaidMessagesPriceInput {
    stars: Bytes,
    channel: bool,
    broadcast_allowed: bool,
}

#[repr(C)]
pub struct SuggestedPostApprovalInput {
    from: Bytes,
    price: Bytes,
    date: Bytes,
    time: Bytes,
    comment: Bytes,
    rejected: bool,
    ton: bool,
    scheduled: bool,
}

#[repr(C)]
pub struct SuggestedPostSuccessInput {
    price: Bytes,
    ton: bool,
}

fn currency(ton: bool) -> &'static [u8] {
    if ton {
        b" TON"
    } else {
        b" stars"
    }
}

#[no_mangle]
pub unsafe extern "C" fn tg_export_html_paid_messages_refunded(
    input: &PaidMessagesRefundedInput,
    context: *mut c_void,
    write: Write,
) {
    let peer = unsafe { input.peer.read() };
    let stars = unsafe { input.stars.read() };
    let messages = unsafe { input.messages.read() };
    let text = if input.out {
        [
            b"You refunded ",
            stars,
            b" Stars for ",
            messages,
            b" messages to ",
            peer,
        ]
        .concat()
    } else {
        [
            peer,
            b" refunded ",
            stars,
            b" Stars for ",
            messages,
            b" messages to you",
        ]
        .concat()
    };
    unsafe { write(context, text.as_ptr(), text.len()) };
}

#[no_mangle]
pub unsafe extern "C" fn tg_export_html_paid_messages_price(
    input: &PaidMessagesPriceInput,
    context: *mut c_void,
    write: Write,
) {
    if input.channel && !input.broadcast_allowed {
        let text = b"Direct messages were disabled.";
        unsafe { write(context, text.as_ptr(), text.len()) };
        return;
    }
    let prefix: &[u8] = if input.channel {
        b"Price per direct message changed to "
    } else {
        b"Price per message changed to "
    };
    let stars = unsafe { input.stars.read() };
    let text = [prefix, stars, b" Telegram Stars."].concat();
    unsafe { write(context, text.as_ptr(), text.len()) };
}

#[no_mangle]
pub unsafe extern "C" fn tg_export_html_suggested_post_approval(
    input: &SuggestedPostApprovalInput,
    context: *mut c_void,
    write: Write,
) {
    let mut text = unsafe { input.from.read() }.to_vec();
    text.extend_from_slice(if input.rejected {
        b" rejected your suggested post"
    } else {
        b" approved your suggested post"
    });
    let price = unsafe { input.price.read() };
    if !price.is_empty() {
        text.extend_from_slice(b", for ");
        text.extend_from_slice(price);
        text.extend_from_slice(currency(input.ton));
    }
    if input.scheduled {
        text.extend_from_slice(b", ");
        text.extend_from_slice(unsafe { input.date.read() });
        text.extend_from_slice(b" at ");
        text.extend_from_slice(unsafe { input.time.read() });
    }
    let comment = unsafe { input.comment.read() };
    if comment.is_empty() {
        text.push(b'.');
    } else {
        text.extend_from_slice(b", with comment: &quot;");
        append_escaped(&mut text, comment);
        text.extend_from_slice(b"&quot;");
    }
    unsafe { write(context, text.as_ptr(), text.len()) };
}

#[no_mangle]
pub unsafe extern "C" fn tg_export_html_suggested_post_success(
    input: &SuggestedPostSuccessInput,
    context: *mut c_void,
    write: Write,
) {
    let price = unsafe { input.price.read() };
    let text = [
        b"The paid post was shown for 24 hours and ",
        price,
        currency(input.ton),
        b" were transferred to the channel.",
    ]
    .concat();
    unsafe { write(context, text.as_ptr(), text.len()) };
}

#[no_mangle]
pub unsafe extern "C" fn tg_export_html_suggested_post_refund(
    payer_initiated: bool,
    context: *mut c_void,
    write: Write,
) {
    let text: &[u8] = if payer_initiated {
        b"The user refunded the payment, post was deleted."
    } else {
        b"The admin deleted the post early, the payment was refunded."
    };
    unsafe { write(context, text.as_ptr(), text.len()) };
}
