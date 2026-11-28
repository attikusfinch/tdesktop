use super::{append_open_tag, borrowed, Bytes, Write};
use std::ffi::c_void;

#[repr(C)]
pub struct ButtonInput {
    action: Bytes,
    style: Bytes,
    value: Bytes,
    forward_text: Bytes,
    peers: *const Bytes,
    peer_count: usize,
    user_id: u64,
    button_id: i32,
    inline_button: bool,
    has_peers: bool,
    requires_password: bool,
    same_peer: bool,
}

fn bool_value(value: bool) -> &'static [u8] {
    if value {
        b"true"
    } else {
        b"false"
    }
}

fn peer_types(peers: &[Bytes]) -> Vec<u8> {
    let mut result = b"%5B".to_vec();
    for (index, peer) in peers.iter().enumerate() {
        if index != 0 {
            result.extend_from_slice(b"%2C");
        }
        result.extend_from_slice(b"%22");
        result.extend_from_slice(unsafe { peer.read() });
        result.extend_from_slice(b"%22");
    }
    result.extend_from_slice(b"%5D");
    result
}

#[no_mangle]
pub unsafe extern "C" fn tg_export_html_open_rich_button(
    input: &ButtonInput,
    tag: Bytes,
    href: Bytes,
    context: *mut c_void,
    write: Write,
) {
    let tag = unsafe { tag.read() };
    let action = unsafe { input.action.read() };
    let style = unsafe { input.style.read() };
    let value = unsafe { input.value.read() };
    let mut classes = if input.inline_button {
        b"rich_button rich_button_inline rich_button_style_".to_vec()
    } else {
        b"rich_button rich_button_block rich_button_style_".to_vec()
    };
    classes.extend_from_slice(if style.is_empty() { b"default" } else { style });
    classes.extend_from_slice(b" rich_button_action_");
    classes.extend_from_slice(action);

    let mut attributes: Vec<(&[u8], &[u8])> = Vec::with_capacity(7);
    attributes.push((b"class", &classes));
    attributes.push((b"data-button-type", action));
    if !style.is_empty() {
        attributes.push((b"data-button-style", style));
    }

    let id;
    let encoded_peers;
    match action {
        b"url" | b"auth" | b"web_view" => {
            attributes.push((b"data-button-url", value));
            if action == b"auth" {
                if !input.forward_text.data.is_null() {
                    attributes.push((b"data-button-forward-text", unsafe {
                        input.forward_text.read()
                    }));
                }
                id = input.button_id.to_string();
                attributes.push((b"data-button-id", id.as_bytes()));
            }
        }
        b"callback" | b"callback_with_password" => {
            attributes.push((b"data-callback-data-base64", value));
            attributes.push((
                b"data-button-requires-password",
                bool_value(input.requires_password),
            ));
        }
        b"switch_inline" | b"switch_inline_same" => {
            attributes.push((b"data-button-query", value));
            attributes.push((b"data-button-same-peer", bool_value(input.same_peer)));
            if input.has_peers {
                encoded_peers = peer_types(unsafe { borrowed(input.peers, input.peer_count) });
                attributes.push((b"data-button-peer-types", &encoded_peers));
            }
        }
        b"user_profile" => {
            id = input.user_id.to_string();
            attributes.push((b"data-button-user-id", id.as_bytes()));
        }
        b"copy_text" => attributes.push((b"data-copy-text", value)),
        b"disabled" => attributes.push((b"aria-disabled", b"true")),
        b"game" | b"buy" => {}
        _ => unreachable!(),
    }

    match tag {
        b"a" => attributes.push((b"href", unsafe { href.read() })),
        b"button" => {
            attributes.push((
                b"onclick",
                b"return ShowTextCopied(decodeURIComponent(this.dataset.copyText))",
            ));
            attributes.push((b"type", b"button"));
        }
        _ => {}
    }

    attributes.sort_unstable_by(|left, right| left.0.cmp(right.0));
    let mut output = Vec::new();
    append_open_tag(&mut output, tag, attributes, 0, false, false);
    unsafe { write(context, output.as_ptr(), output.len()) };
}
