use std::ffi::c_void;

use super::action_fields::{number, raw, write_fields, WriteFields};
use super::{borrow, Bytes};

#[repr(C)]
pub struct ReplyAction {
    reply_to_peer_id: Bytes,
    reply_to_msg_id: i32,
    score: i32,
    action: u8,
}

#[no_mangle]
pub unsafe extern "C" fn desktop_export_json_reply_action(
    input: *const ReplyAction,
    write: WriteFields,
    context: *mut c_void,
) {
    let input = unsafe { &*input };
    let (action, reply_key): (&[u8], &[u8]) = match input.action {
        0 => (br#""pin_message""#, b"message_id"),
        1 => (br#""score_in_game""#, b"game_message_id"),
        2 => (br#""set_chat_wallpaper""#, b"message_id"),
        3 => (br#""set_same_chat_wallpaper""#, b"message_id"),
        _ => return,
    };
    let mut fields = Vec::with_capacity(4);
    fields.push((b"action" as &[u8], raw(action)));
    if input.reply_to_msg_id != 0 {
        fields.push((reply_key, number(input.reply_to_msg_id)));
        let peer = &input.reply_to_peer_id;
        if peer.size != 0 {
            fields.push((
                b"reply_to_peer_id",
                raw(unsafe { borrow(peer.data, peer.size) }),
            ));
        }
    }
    if input.action == 1 {
        fields.push((b"score", number(input.score)));
    }
    write_fields(&fields, write, context);
}
