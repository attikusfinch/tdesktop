use super::{borrowed, escape, Bytes};
use std::ffi::c_void;

#[repr(C)]
pub struct KeyboardButtonInput {
    text: Bytes,
    copy_content: Bytes,
    href: Bytes,
    url: bool,
}

#[repr(C)]
pub struct KeyboardButtonPlan {
    escaped_text: Bytes,
    href: Bytes,
    onclick: Bytes,
    separator: bool,
}

type WriteKeyboardRow = unsafe extern "C" fn(*mut c_void, *const KeyboardButtonPlan, usize);

fn bytes(value: &[u8]) -> Bytes {
    Bytes {
        data: value.as_ptr(),
        size: value.len(),
    }
}

fn copy_handler(content: &[u8]) -> Vec<u8> {
    let mut result = b"return ShowTextCopied('".to_vec();
    for &byte in content {
        if matches!(byte, b'\\' | b'\'') {
            result.push(b'\\');
        }
        result.push(byte);
    }
    result.extend_from_slice(b"');");
    result
}

#[no_mangle]
pub unsafe extern "C" fn tg_export_html_plan_keyboard(
    buttons: *const KeyboardButtonInput,
    button_count: usize,
    row_sizes: *const usize,
    row_count: usize,
    context: *mut c_void,
    write: WriteKeyboardRow,
) {
    let mut buttons = unsafe { borrowed(buttons, button_count) };
    for &size in unsafe { borrowed(row_sizes, row_count) } {
        let (row, rest) = buttons.split_at(size);
        buttons = rest;
        let presentation = row
            .iter()
            .map(|button| {
                let text = escape(unsafe { button.text.read() });
                let onclick = if button.url {
                    Vec::new()
                } else {
                    copy_handler(unsafe { button.copy_content.read() })
                };
                (text, onclick)
            })
            .collect::<Vec<_>>();
        let plans = row
            .iter()
            .zip(&presentation)
            .enumerate()
            .map(|(index, (button, (text, onclick)))| KeyboardButtonPlan {
                escaped_text: bytes(text),
                href: bytes(unsafe { button.href.read() }),
                onclick: bytes(onclick),
                separator: index + 1 < size,
            })
            .collect::<Vec<_>>();
        unsafe { write(context, plans.as_ptr(), plans.len()) };
    }
}
