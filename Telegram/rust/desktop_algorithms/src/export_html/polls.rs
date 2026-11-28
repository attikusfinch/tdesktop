use super::{append_close_tag, borrowed, open_div, text_div, Bytes, Write};
use std::ffi::c_void;

#[repr(C)]
pub struct PollRow {
    text: Bytes,
    votes: i32,
    chosen: bool,
}

#[repr(C)]
pub struct PollCard {
    title: Bytes,
    note: Bytes,
    depth: usize,
    total_votes: i32,
    show_total: bool,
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
pub unsafe extern "C" fn tg_export_html_poll_card(
    rows: *const PollRow,
    count: usize,
    card: &PollCard,
    context: *mut c_void,
    write: Write,
) {
    let rows = unsafe { borrowed(rows, count) };
    let mut output = Vec::new();
    let depth = card.depth;
    let body_depth = depth + 2;
    open_div(&mut output, b"media_wrap clearfix", depth);
    open_div(&mut output, b"media_poll", depth + 1);
    open_div(&mut output, b"question bold", body_depth);
    output.extend_from_slice(unsafe { card.title.read() });
    append_close_tag(&mut output, b"</div>\n", body_depth);
    text_div(
        &mut output,
        b"details",
        unsafe { card.note.read() },
        body_depth,
    );
    for row in rows {
        open_div(&mut output, b"answer", body_depth);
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
        append_close_tag(&mut output, b"</div>\n", body_depth);
    }
    if card.show_total {
        open_div(&mut output, b"total details\t", body_depth);
        append_votes(&mut output, card.total_votes);
        append_close_tag(&mut output, b"</div>\n", body_depth);
    }
    append_close_tag(&mut output, b"</div>\n", depth + 1);
    append_close_tag(&mut output, b"</div>\n", depth);
    unsafe { write(context, output.as_ptr(), output.len()) };
}
