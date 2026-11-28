use super::{append_container, append_object, append_string, borrow, Bytes, Value, Write};
use std::ffi::c_void;

#[repr(C)]
pub struct ButtonAction {
    kind: Bytes,
    text: Bytes,
    forward_text: Bytes,
    peers: *const Bytes,
    peer_count: usize,
    user_id: u64,
    button_id: i32,
    has_forward_text: u8,
    has_peer_types: u8,
    requires_password: u8,
    same_peer: u8,
}

fn boolean(value: u8) -> Value<'static> {
    Value::Raw(if value == 0 { b"false" } else { b"true" })
}

#[no_mangle]
pub unsafe extern "C" fn desktop_export_json_button_action(
    action: *const ButtonAction,
    depth: usize,
    write: Write,
    context: *mut c_void,
) {
    let action = unsafe { &*action };
    let kind = unsafe { borrow(action.kind.data, action.kind.size) };
    let text = Value::String(unsafe { borrow(action.text.data, action.text.size) });
    let mut fields: Vec<(&[u8], Value<'_>)> = Vec::with_capacity(4);
    fields.push((b"type", Value::String(kind)));
    let id;
    let mut peers_json = Vec::new();
    match kind {
        b"url" | b"web_view" => fields.push((b"url", text)),
        b"auth" => {
            fields.push((b"url", text));
            if action.has_forward_text != 0 {
                let forward = unsafe { borrow(action.forward_text.data, action.forward_text.size) };
                fields.push((b"forward_text", Value::String(forward)));
            }
            id = action.button_id.to_string();
            fields.push((b"button_id", Value::Raw(id.as_bytes())));
        }
        b"callback" | b"callback_with_password" => {
            fields.push((b"requires_password", boolean(action.requires_password)));
            fields.push((b"dataBase64", text));
            fields.push((b"data", Value::String(b"")));
        }
        b"switch_inline" | b"switch_inline_same" => {
            fields.push((b"query", text));
            fields.push((b"same_peer", boolean(action.same_peer)));
            if action.has_peer_types != 0 {
                let peers = unsafe { borrow(action.peers, action.peer_count) };
                if peers.is_empty() {
                    peers_json.extend_from_slice(b"[]");
                } else {
                    append_container(&mut peers_json, depth + 1, *b"[]", peers, |output, peer| {
                        append_string(output, unsafe { borrow(peer.data, peer.size) });
                    });
                }
                fields.push((b"peer_types", Value::Raw(&peers_json)));
            }
        }
        b"user_profile" => {
            id = action.user_id.to_string();
            fields.push((b"user_id", Value::String(id.as_bytes())));
        }
        b"copy_text" => fields.push((b"copy_text", text)),
        b"game" | b"buy" | b"disabled" => {}
        _ => unreachable!(),
    }
    let mut output = Vec::new();
    append_object(&mut output, depth, fields);
    write(context, output.as_ptr(), output.len());
}
