use super::{append_escaped, borrowed, Bytes, Write};
use std::ffi::c_void;

#[repr(C)]
pub struct BotAllowedInput {
    app: Bytes,
    domain: Bytes,
    attach_menu: bool,
    from_request: bool,
    has_app: bool,
}

#[no_mangle]
pub unsafe extern "C" fn tg_export_html_bot_allowed(
    input: &BotAllowedInput,
    context: *mut c_void,
    write: Write,
) {
    let mut text = b"You allowed this bot to message you ".to_vec();
    if input.attach_menu {
        text.extend_from_slice(b"when you added it in the attachment menu.");
    } else if input.from_request {
        text.extend_from_slice(b"in his web-app.");
    } else if input.has_app {
        text.extend_from_slice(b"when you opened ");
        append_escaped(&mut text, unsafe { input.app.read() });
    } else {
        text.extend_from_slice(b"when you logged in on ");
        append_escaped(&mut text, unsafe { input.domain.read() });
    }
    unsafe { write(context, text.as_ptr(), text.len()) };
}

#[no_mangle]
pub unsafe extern "C" fn tg_export_html_secure_values_sent(
    types: *const i32,
    count: usize,
    context: *mut c_void,
    write: Write,
) {
    let types = unsafe { borrowed(types, count) };
    let mut text = b"You have sent the following documents: ".to_vec();
    for (index, &kind) in types.iter().enumerate() {
        if index > 0 {
            text.extend_from_slice(if index + 1 == count { b" and " } else { b", " });
        }
        let label: &[u8] = match kind {
            0 => b"Personal details",
            1 => b"Passport",
            2 => b"Driver license",
            3 => b"Identity card",
            4 => b"Internal passport",
            5 => b"Address information",
            6 => b"Utility bill",
            7 => b"Bank statement",
            8 => b"Rental agreement",
            9 => b"Passport registration",
            10 => b"Temporary registration",
            11 => b"Phone number",
            12 => b"Email",
            _ => b"",
        };
        text.extend_from_slice(label);
    }
    unsafe { write(context, text.as_ptr(), text.len()) };
}
