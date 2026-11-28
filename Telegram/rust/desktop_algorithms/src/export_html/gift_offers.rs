use super::{Bytes, Write};
use std::ffi::c_void;

#[repr(C)]
pub struct GiftOfferInput {
    title: Bytes,
    other_name: Bytes,
    deadline: Bytes,
    whole: i64,
    nano: i64,
    number: i32,
    ton: bool,
    out: bool,
    outcome: bool,
    expired: bool,
    accepted: bool,
    declined: bool,
}

fn price_text(input: &GiftOfferInput) -> String {
    let negative = input.whole < 0;
    let borrow = negative && input.nano != 0;
    let whole = input.whole.unsigned_abs() - u64::from(borrow);
    let nano = if borrow {
        1_000_000_000 - input.nano
    } else {
        input.nano
    };
    let sign = if negative { "-" } else { "" };
    let mut text = format!("{sign}{whole}");
    if nano != 0 {
        let fraction = format!("{nano:09}");
        text.push('.');
        text.push_str(fraction.trim_end_matches('0'));
    }
    text.push_str(if input.ton { " TON" } else { " stars" });
    text
}

#[no_mangle]
pub unsafe extern "C" fn tg_export_html_gift_offer(
    input: &GiftOfferInput,
    context: *mut c_void,
    write: Write,
) {
    let title = unsafe { input.title.read() };
    let other = unsafe { input.other_name.read() };
    let mut name = Vec::new();
    if title.is_empty() {
        name.extend_from_slice(if input.outcome && input.out {
            b"your gift"
        } else {
            b"a gift"
        });
    } else {
        if input.outcome && input.out {
            name.extend_from_slice(b"your ");
        }
        name.extend_from_slice(title);
        name.extend_from_slice(b" #");
        name.extend_from_slice(input.number.to_string().as_bytes());
    }

    let price = price_text(input);
    let price = price.as_bytes();
    let text = if input.outcome {
        match (input.out, input.expired) {
            (true, true) => [
                b"The offer from ",
                other,
                b" to buy ",
                &name,
                b" for ",
                price,
                b" has expired.",
            ]
            .concat(),
            (true, false) => [
                b"You rejected ",
                other,
                b"'s offer to buy ",
                &name,
                b" for ",
                price,
                b".",
            ]
            .concat(),
            (false, true) => [
                b"Your offer to buy " as &[u8],
                &name,
                b" for ",
                price,
                b" has expired.",
            ]
            .concat(),
            (false, false) => [
                other,
                b" rejected your offer to buy ",
                &name,
                b" for ",
                price,
                b".",
            ]
            .concat(),
        }
    } else {
        let mut text = if input.out {
            [b"You offered ", price, b" for ", &name, b". "].concat()
        } else {
            [b"An offer to buy " as &[u8], &name, b" for ", price, b". "].concat()
        };
        if input.accepted {
            text.extend_from_slice(b"This offer was accepted.");
        } else if input.declined {
            text.extend_from_slice(b"This offer was rejected.");
        } else {
            text.extend_from_slice(b"This offer expires on ");
            text.extend_from_slice(unsafe { input.deadline.read() });
            text.push(b'.');
        }
        text
    };
    unsafe { write(context, text.as_ptr(), text.len()) };
}
