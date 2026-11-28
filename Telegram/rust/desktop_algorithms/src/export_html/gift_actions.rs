use super::{append_escaped, Bytes, Write};
use std::ffi::c_void;

#[repr(u8)]
enum GiftAction {
    PaymentSent,
    PaymentRefunded,
    GiftPremium,
    GiftCredits,
    GiftCode,
    GiveawayLaunch,
    GiveawayResults,
    PrizeStars,
}

#[repr(C)]
pub struct GiftActionInput {
    peer: Bytes,
    amount: Bytes,
    cost: Bytes,
    invoice: Bytes,
    count: i32,
    action: GiftAction,
    recurring_init: bool,
    recurring_used: bool,
    unclaimed: bool,
    via_giveaway: bool,
    credits: bool,
    ton: bool,
}

#[no_mangle]
pub unsafe extern "C" fn tg_export_html_gift_action(
    input: &GiftActionInput,
    context: *mut c_void,
    write: Write,
) {
    let peer = unsafe { input.peer.read() };
    let amount = unsafe { input.amount.read() };
    let cost = unsafe { input.cost.read() };
    let mut text = Vec::new();
    match input.action {
        GiftAction::PaymentSent if input.recurring_used => {
            text.extend_from_slice(b"You were charged ");
            text.extend_from_slice(amount);
            text.extend_from_slice(b" via recurring payment");
        }
        GiftAction::PaymentSent => {
            text.extend_from_slice(b"You have successfully transferred ");
            text.extend_from_slice(amount);
            text.extend_from_slice(b" for ");
            text.extend_from_slice(unsafe { input.invoice.read() });
            if input.recurring_init {
                text.extend_from_slice(b" and allowed future recurring payments");
            }
        }
        GiftAction::PaymentRefunded => {
            text.extend_from_slice(peer);
            text.extend_from_slice(b" refunded back ");
            text.extend_from_slice(amount);
        }
        GiftAction::GiftPremium | GiftAction::GiftCredits => {
            text.extend_from_slice(peer);
            text.extend_from_slice(b" sent you a gift");
            let premium = matches!(input.action, GiftAction::GiftPremium);
            let has_amount = if premium {
                input.count != 0
            } else {
                !amount.is_empty()
            };
            if has_amount && !cost.is_empty() {
                text.extend_from_slice(b" for ");
                append_escaped(&mut text, cost);
                if premium {
                    text.extend_from_slice(b": Telegram Premium for ");
                    text.extend_from_slice(input.count.to_string().as_bytes());
                    text.extend_from_slice(b" days");
                } else {
                    text.extend_from_slice(b": ");
                    text.extend_from_slice(amount);
                    text.extend_from_slice(if input.ton {
                        b" TON"
                    } else {
                        b" Telegram Stars"
                    });
                }
            }
            text.push(b'.');
        }
        GiftAction::GiftCode => {
            let (prefix, suffix): (&[u8], &[u8]) = if input.unclaimed {
                (
                    b"This is an unclaimed Telegram Premium for ",
                    b" prize in a giveaway organized by a channel.",
                )
            } else if input.via_giveaway {
                (
                    b"You won a Telegram Premium for ",
                    b" prize in a giveaway organized by a channel.",
                )
            } else {
                (
                    b"You've received a Telegram Premium for ",
                    b" gift from a channel.",
                )
            };
            text.extend_from_slice(prefix);
            text.extend_from_slice(input.count.to_string().as_bytes());
            text.extend_from_slice(if input.count > 1 { b" days" } else { b" day" });
            text.extend_from_slice(suffix);
        }
        GiftAction::GiveawayLaunch => {
            text.extend_from_slice(peer);
            text.extend_from_slice(
                b" just started a giveaway of Telegram Premium subscriptions to its followers.",
            );
        }
        GiftAction::GiveawayResults if input.count == 0 => {
            text.extend_from_slice(b"No winners of the giveaway could be selected.");
        }
        GiftAction::GiveawayResults => {
            if input.unclaimed {
                text.extend_from_slice(b"Some winners of the giveaway were randomly ");
            } else {
                text.extend_from_slice(input.count.to_string().as_bytes());
                text.extend_from_slice(b" of the giveaway was randomly ");
            }
            text.extend_from_slice(b"selected by Telegram and received ");
            text.extend_from_slice(if input.credits {
                b"their prize."
            } else {
                b"private messages with giftcodes."
            });
        }
        GiftAction::PrizeStars => {
            text.extend_from_slice(b"You won a prize in a giveaway organized by ");
            text.extend_from_slice(peer);
            text.extend_from_slice(b".\n Your prize is ");
            text.extend_from_slice(amount);
            text.extend_from_slice(b" Telegram Stars.");
        }
    }
    unsafe { write(context, text.as_ptr(), text.len()) };
}
