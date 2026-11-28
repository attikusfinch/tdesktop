use super::{borrowed, Bytes, Write};
use std::ffi::c_void;

#[repr(C)]
pub struct PollRow {
    text: Bytes,
    votes: i32,
    chosen: bool,
}

#[repr(C)]
pub struct PollRowTags {
    answer_open: Bytes,
    answer_close: Bytes,
    total_open: Bytes,
    total_close: Bytes,
}

fn append_votes(output: &mut Vec<u8>, votes: i32) {
    if votes <= 0 {
        output.extend_from_slice(b"No votes");
        return;
    }
    output.extend_from_slice(votes.to_string().as_bytes());
    output.extend_from_slice(if votes == 1 { b" vote" } else { b" votes" });
}

#[no_mangle]
pub unsafe extern "C" fn tg_export_html_poll_rows(
    rows: *const PollRow,
    count: usize,
    tags: &PollRowTags,
    total_votes: i32,
    context: *mut c_void,
    write: Write,
) {
    let rows = unsafe { borrowed(rows, count) };
    let answer_open = unsafe { tags.answer_open.read() };
    let answer_close = unsafe { tags.answer_close.read() };
    let total_open = unsafe { tags.total_open.read() };
    let mut output = Vec::new();
    for row in rows {
        output.extend_from_slice(answer_open);
        output.extend_from_slice(b"- ");
        output.extend_from_slice(unsafe { row.text.read() });
        if row.votes != 0 {
            output.extend_from_slice(b" <span class=\"details\">");
            append_votes(&mut output, row.votes);
            if row.chosen {
                output.extend_from_slice(b", chosen vote");
            }
            output.extend_from_slice(b"</span>");
        }
        output.extend_from_slice(answer_close);
    }
    if !total_open.is_empty() {
        output.extend_from_slice(total_open);
        append_votes(&mut output, total_votes);
        output.extend_from_slice(unsafe { tags.total_close.read() });
    }
    unsafe { write(context, output.as_ptr(), output.len()) };
}
