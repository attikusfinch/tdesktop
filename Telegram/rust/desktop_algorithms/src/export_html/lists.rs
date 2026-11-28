use super::{append_escaped, append_open_tag, Bytes, Write};
use std::ffi::{c_char, c_void, CStr};

#[repr(C)]
pub struct ListInput {
    list_type: Bytes,
    start: i32,
    ordered: bool,
    reversed: bool,
    has_start: bool,
}

#[repr(C)]
pub struct ListItemInput {
    num: Bytes,
    item_type: Bytes,
    value: i32,
    has_value: bool,
    blocks: bool,
    task: bool,
    checked: bool,
}

fn plan_list(ordered: bool, list_type: Option<&[u8]>) -> (&'static CStr, &'static [u8], bool) {
    if ordered {
        let native_type = matches!(list_type, Some([b'1' | b'a' | b'A' | b'i' | b'I']));
        (c"ol", b"ordered-list", native_type)
    } else {
        (c"ul", b"list", false)
    }
}

#[no_mangle]
pub unsafe extern "C" fn tg_export_html_open_rich_list(
    input: &ListInput,
    depth: usize,
    context: *mut c_void,
    write: Write,
) -> *const c_char {
    let list_type = (input.ordered && !input.list_type.data.is_null())
        .then(|| unsafe { input.list_type.read() });
    let (tag, kind, native_type) = plan_list(input.ordered, list_type);
    let start = (input.ordered && input.has_start).then(|| input.start.to_string());
    let attributes = [
        Some((b"class".as_slice(), b"rich_block rich_list".as_slice())),
        list_type
            .filter(|_| !native_type)
            .map(|value| (b"data-list-type".as_slice(), value)),
        Some((b"data-rich-kind".as_slice(), kind)),
        (input.ordered && input.reversed).then_some((b"reversed".as_slice(), b"".as_slice())),
        start
            .as_ref()
            .map(|value| (b"start".as_slice(), value.as_bytes())),
        list_type
            .filter(|_| native_type)
            .map(|value| (b"type".as_slice(), value)),
    ];
    let mut output = Vec::new();
    append_open_tag(
        &mut output,
        tag.to_bytes(),
        attributes.into_iter().flatten(),
        depth,
        true,
        false,
    );
    unsafe { write(context, output.as_ptr(), output.len()) };
    tag.as_ptr()
}

#[no_mangle]
pub unsafe extern "C" fn tg_export_html_open_rich_list_item(
    input: &ListItemInput,
    ordered: bool,
    depth: usize,
    context: *mut c_void,
    write: Write,
) -> *const c_char {
    let num = (!input.num.data.is_null()).then(|| unsafe { input.num.read() });
    let item_type = (!input.item_type.data.is_null()).then(|| unsafe { input.item_type.read() });
    let (content_kind, content_tag): (&[u8], &CStr) = if input.blocks {
        (b"blocks", c"div")
    } else {
        (b"text", c"span")
    };
    let number_marker = num.filter(|value| ordered && !input.task && !value.is_empty());
    let class: &[u8] = if input.task {
        b"rich_list_item rich_task_item"
    } else if number_marker.is_some() {
        b"rich_list_item rich_order_item"
    } else {
        b"rich_list_item"
    };
    let value = input.has_value.then(|| input.value.to_string());
    let attributes = [
        Some((b"class".as_slice(), class)),
        item_type.map(|value| (b"data-item-type".as_slice(), value)),
        num.map(|value| (b"data-num".as_slice(), value)),
        Some((b"data-rich-content".as_slice(), content_kind)),
        value
            .as_ref()
            .map(|value| (b"value".as_slice(), value.as_bytes())),
    ];
    let mut output = Vec::new();
    append_open_tag(
        &mut output,
        b"li",
        attributes.into_iter().flatten(),
        depth,
        true,
        false,
    );
    if input.task {
        let (checked, glyph): (&[u8], &[u8]) = if input.checked {
            (b"true", b"\xE2\x98\x91")
        } else {
            (b"false", b"\xE2\x98\x90")
        };
        append_open_tag(
            &mut output,
            b"span",
            [
                (b"aria-checked".as_slice(), checked),
                (b"class".as_slice(), b"rich_task_marker".as_slice()),
                (b"role".as_slice(), b"checkbox".as_slice()),
            ],
            0,
            false,
            false,
        );
        output.extend_from_slice(glyph);
        output.extend_from_slice(b"</span>");
    } else if let Some(marker) = number_marker {
        append_open_tag(
            &mut output,
            b"span",
            [(b"class".as_slice(), b"rich_order_marker".as_slice())],
            0,
            false,
            false,
        );
        append_escaped(&mut output, marker);
        output.extend_from_slice(b"</span>");
    }
    append_open_tag(
        &mut output,
        content_tag.to_bytes(),
        [(b"class".as_slice(), b"rich_list_content".as_slice())],
        0,
        false,
        false,
    );
    unsafe { write(context, output.as_ptr(), output.len()) };
    content_tag.as_ptr()
}
