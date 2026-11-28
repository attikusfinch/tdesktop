use super::Bytes;
use std::ffi::c_void;

#[repr(C)]
pub struct DialogCardInput {
    kind: u32,
    count: i32,
    outgoing: u8,
}

#[repr(C)]
pub struct DialogCardPlan {
    type_label: Bytes,
    fallback_name: Bytes,
    first_name_override: Bytes,
    count_text: Bytes,
    use_last_name: u8,
    saved_messages_color: u8,
    link: u8,
}

fn span(value: &[u8]) -> Bytes {
    Bytes {
        data: value.as_ptr(),
        size: value.len(),
    }
}

#[no_mangle]
pub unsafe extern "C" fn tg_export_html_plan_dialog_card(
    input: DialogCardInput,
    context: *mut c_void,
    write: unsafe extern "C" fn(*mut c_void, *const DialogCardPlan),
) {
    let (type_label, fallback_name): (&[u8], &[u8]) = match input.kind {
        0 => (b"unknown", b"Deleted Account"),
        1..=4 => (b"private", b"Deleted Account"),
        5 => (b"bot", b"Deleted Account"),
        6..=8 => (b"group", b"Deleted Group"),
        9..=10 => (b"channel", b"Deleted Channel"),
        _ => (b"", b""),
    };
    let first_name_override: &[u8] = match input.kind {
        1 => b"Saved messages",
        2 => b"Replies",
        3 => b"Verification Codes",
        _ => b"",
    };
    let noun = if input.outgoing != 0 {
        "outgoing message"
    } else {
        "message"
    };
    let count_text = match input.count {
        0 => format!("No {noun}s"),
        1 => format!("1 {noun}"),
        count => format!("{count} {noun}s"),
    };
    let plan = DialogCardPlan {
        type_label: span(type_label),
        fallback_name: span(fallback_name),
        first_name_override: span(first_name_override),
        count_text: span(count_text.as_bytes()),
        use_last_name: u8::from(matches!(input.kind, 4 | 5)),
        saved_messages_color: u8::from(!first_name_override.is_empty()),
        link: u8::from(input.count > 0),
    };
    unsafe { write(context, &plan) };
}
