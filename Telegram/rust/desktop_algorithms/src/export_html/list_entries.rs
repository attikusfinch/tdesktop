use super::{append_close_tag, append_open_tag, borrowed, open_div, text_div, Bytes, Write};
use std::ffi::c_void;

#[repr(C)]
pub struct GenericListEntryBody {
    info: Bytes,
    name: Bytes,
    subname: Bytes,
    details: *const Bytes,
    detail_count: usize,
    depth: usize,
}

#[repr(C)]
pub struct SummarySection {
    label: Bytes,
    section_type: Bytes,
    link: Bytes,
    count: i32,
}

#[no_mangle]
pub unsafe extern "C" fn tg_export_html_generic_list_entry_body(
    input: &GenericListEntryBody,
    context: *mut c_void,
    write: Write,
) {
    let mut output = Vec::new();
    let depth = input.depth;
    open_div(&mut output, b"body", depth);
    for (class, value) in [
        (b"pull_right info details".as_slice(), &input.info),
        (b"name bold".as_slice(), &input.name),
        (b"subname bold".as_slice(), &input.subname),
    ] {
        let text = unsafe { value.read() };
        if !text.is_empty() {
            text_div(&mut output, class, text, depth + 1);
        }
    }
    for detail in unsafe { borrowed(input.details, input.detail_count) } {
        text_div(
            &mut output,
            b"details_entry details",
            unsafe { detail.read() },
            depth + 1,
        );
    }
    append_close_tag(&mut output, b"</div>\n", depth);
    unsafe { write(context, output.as_ptr(), output.len()) };
}

unsafe fn append_summary_section(output: &mut Vec<u8>, input: &SummarySection, depth: usize) {
    let class = [b"section block_link ".as_slice(), unsafe {
        input.section_type.read()
    }]
    .concat();
    let href = [unsafe { input.link.read() }, b"#allow_back"].concat();
    append_open_tag(
        output,
        b"a",
        [
            (b"class".as_slice(), &class[..]),
            (b"href".as_slice(), &href[..]),
        ],
        depth,
        true,
        false,
    );
    text_div(
        output,
        b"counter details",
        input.count.to_string().as_bytes(),
        depth + 1,
    );
    text_div(
        output,
        b"label bold",
        unsafe { input.label.read() },
        depth + 1,
    );
    append_close_tag(output, b"</a>\n", depth);
}

#[no_mangle]
pub unsafe extern "C" fn tg_export_html_summary_sections(
    entries: *const SummarySection,
    count: usize,
    depth: usize,
    context: *mut c_void,
    write: Write,
) {
    let mut output = Vec::new();
    for entry in unsafe { borrowed(entries, count) } {
        unsafe { append_summary_section(&mut output, entry, depth) };
    }
    unsafe { write(context, output.as_ptr(), output.len()) };
}
