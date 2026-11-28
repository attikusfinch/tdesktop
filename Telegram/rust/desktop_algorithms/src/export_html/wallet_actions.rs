use super::{append_escaped, Bytes, Write};
use std::ffi::c_void;

#[repr(C)]
pub struct GramTransferInput {
    amount: Bytes,
    peer: Bytes,
    address: Bytes,
    provider: Bytes,
    transaction_id: Bytes,
    comment: Bytes,
    encrypted_open: Bytes,
    encrypted_close: Bytes,
    out: bool,
}

#[repr(C)]
pub struct WalletTonConnectRequestInput {
    topic: Bytes,
    accepted: bool,
    declined: bool,
}

#[no_mangle]
pub unsafe extern "C" fn tg_export_html_gram_transfer(
    input: &GramTransferInput,
    context: *mut c_void,
    write: Write,
) {
    let amount = unsafe { input.amount.read() };
    let peer = unsafe { input.peer.read() };
    let address = unsafe { input.address.read() };
    let provider = unsafe { input.provider.read() };
    let transaction_id = unsafe { input.transaction_id.read() };
    let comment = unsafe { input.comment.read() };
    let encrypted_open = unsafe { input.encrypted_open.read() };
    let encrypted_close = unsafe { input.encrypted_close.read() };
    let mut text = if input.out {
        [b"You sent ", amount, b" to ", peer].concat()
    } else if !provider.is_empty() {
        let mut text = [b"You topped up ", amount, b" via "].concat();
        append_escaped(&mut text, provider);
        text
    } else {
        peer.to_vec()
    };
    if !address.is_empty() {
        text.extend_from_slice(b" (");
        append_escaped(&mut text, address);
        text.push(b')');
    }
    if !input.out && provider.is_empty() {
        text.extend_from_slice(b" sent you ");
        text.extend_from_slice(amount);
    }
    if !transaction_id.is_empty() {
        text.extend_from_slice(b", transaction ");
        append_escaped(&mut text, transaction_id);
    }
    if !encrypted_open.is_empty() {
        text.extend_from_slice(b", with an ");
        text.extend_from_slice(encrypted_open);
        text.extend_from_slice(b"encrypted comment");
        text.extend_from_slice(encrypted_close);
    } else if !comment.is_empty() {
        text.extend_from_slice(b", with comment: &laquo;");
        append_escaped(&mut text, comment);
        text.extend_from_slice(b"&raquo;");
    }
    unsafe { write(context, text.as_ptr(), text.len()) };
}

#[no_mangle]
pub unsafe extern "C" fn tg_export_html_wallet_ton_connect_request(
    input: &WalletTonConnectRequestInput,
    context: *mut c_void,
    write: Write,
) {
    let mut text = if input.accepted {
        b"You approved a TON Connect request".to_vec()
    } else if input.declined {
        b"You declined a TON Connect request".to_vec()
    } else {
        b"You received a TON Connect request".to_vec()
    };
    let topic = unsafe { input.topic.read() };
    if !topic.is_empty() {
        text.extend_from_slice(b" &laquo;");
        append_escaped(&mut text, topic);
        text.extend_from_slice(b"&raquo;");
    }
    text.push(b'.');
    unsafe { write(context, text.as_ptr(), text.len()) };
}
