use super::{append_open_tag, Bytes, Write};
use std::ffi::c_void;

const URL: u8 = 1;
const HASHTAG: u8 = 2;
const BOT_COMMAND: u8 = 3;
const CASHTAG: u8 = 4;
const MENTION_NAME: u8 = 5;

#[repr(C)]
pub struct RichLinkMarkup {
    href: Bytes,
    action: Bytes,
    id: u64,
    kind: u8,
    active: bool,
}

#[no_mangle]
pub unsafe extern "C" fn tg_export_html_open_rich_link(
    input: &RichLinkMarkup,
    context: *mut c_void,
    write: Write,
) {
    let mut attributes: Vec<(&[u8], &[u8])> = Vec::with_capacity(3);
    if !input.active {
        attributes.push((b"class", b"rich_inert_link"));
    }
    let id;
    let onclick: &[u8] = match input.kind {
        URL if input.id != 0 => {
            id = input.id.to_string();
            attributes.push((b"data-webpage-id", id.as_bytes()));
            b""
        }
        HASHTAG | CASHTAG => {
            attributes.push((b"data-tag", unsafe { input.action.read() }));
            if input.kind == HASHTAG {
                b"return ShowHashtag(this.dataset.tag)"
            } else {
                b"return ShowCashtag(this.dataset.tag)"
            }
        }
        BOT_COMMAND => {
            attributes.push((b"data-command", unsafe { input.action.read() }));
            b"return ShowBotCommand(this.dataset.command)"
        }
        MENTION_NAME => {
            id = input.id.to_string();
            attributes.push((b"data-user-id", id.as_bytes()));
            b"return ShowMentionName()"
        }
        _ => b"",
    };
    let tag: &[u8] = if input.active {
        attributes.push((b"href", unsafe { input.href.read() }));
        if !onclick.is_empty() {
            attributes.push((b"onclick", onclick));
        }
        b"a"
    } else {
        b"span"
    };
    let mut output = Vec::new();
    append_open_tag(&mut output, tag, attributes, 0, false, false);
    unsafe { write(context, output.as_ptr(), output.len()) };
}
