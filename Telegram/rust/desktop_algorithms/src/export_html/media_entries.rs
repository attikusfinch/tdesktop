use super::{append_close_tag, append_escaped, append_open_tag, borrowed, Bytes, Write};
use std::ffi::c_void;

#[repr(C)]
pub struct MediaEntryRow {
    link: Bytes,
    title: Bytes,
    info: Bytes,
    details: *const Bytes,
    detail_count: usize,
    depth: usize,
    has_link: bool,
}

#[repr(C)]
pub struct StoryEntryRow {
    row: MediaEntryRow,
    image: Bytes,
    caption: Bytes,
    width: i32,
    height: i32,
    has_image: bool,
}

fn open_div(output: &mut Vec<u8>, class: &[u8], depth: usize) {
    append_open_tag(
        output,
        b"div",
        [(b"class".as_slice(), class)],
        depth,
        true,
        false,
    );
}

fn open_link(output: &mut Vec<u8>, class: &[u8], href: &[u8], depth: usize) {
    append_open_tag(
        output,
        b"a",
        [(b"class".as_slice(), class), (b"href".as_slice(), href)],
        depth,
        true,
        false,
    );
}

fn text_div(output: &mut Vec<u8>, class: &[u8], text: &[u8], depth: usize) {
    open_div(output, class, depth);
    append_escaped(output, text);
    append_close_tag(output, b"</div>\n", depth);
}

unsafe fn render_row(row: &MediaEntryRow, story: Option<&StoryEntryRow>) -> Vec<u8> {
    let mut output = Vec::new();
    let depth = row.depth;
    let href = row
        .has_link
        .then(|| [unsafe { row.link.read() }, b"#allow_back"].concat());
    open_div(&mut output, b"entry clearfix", depth);
    let wrap_class = b"pull_left userpic_wrap";
    if let Some(href) = &href {
        open_link(&mut output, wrap_class, href, depth + 1);
    } else {
        open_div(&mut output, wrap_class, depth + 1);
    }
    if let Some(story) = story {
        if story.has_image {
            let style = format!("width: {}px; height: {}px", story.width, story.height);
            append_open_tag(
                &mut output,
                b"img",
                [
                    (b"class".as_slice(), b"story".as_slice()),
                    (b"src".as_slice(), unsafe { story.image.read() }),
                    (b"style".as_slice(), style.as_bytes()),
                ],
                depth + 2,
                true,
                true,
            );
        }
    } else {
        open_div(&mut output, b"userpic audio_icon", depth + 2);
        append_close_tag(&mut output, b"</div>\n", depth + 2);
    }
    let wrap_close: &[u8] = if href.is_some() {
        b"</a>\n"
    } else {
        b"</div>\n"
    };
    append_close_tag(&mut output, wrap_close, depth + 1);

    open_div(&mut output, b"body", depth + 1);
    let info = unsafe { row.info.read() };
    if !info.is_empty() {
        text_div(&mut output, b"pull_right info details", info, depth + 2);
    }
    let title = unsafe { row.title.read() };
    if !title.is_empty() {
        if let Some(href) = &href {
            open_link(&mut output, b"block_link expanded", href, depth + 2);
            text_div(&mut output, b"name bold", title, depth + 3);
            append_close_tag(&mut output, b"</a>\n", depth + 2);
        } else {
            text_div(&mut output, b"name bold", title, depth + 2);
        }
    }
    if let Some(story) = story {
        let caption = unsafe { story.caption.read() };
        if !caption.is_empty() {
            open_div(&mut output, b"text", depth + 2);
            output.extend_from_slice(caption);
            append_close_tag(&mut output, b"</div>\n", depth + 2);
        }
    }
    for detail in unsafe { borrowed(row.details, row.detail_count) } {
        text_div(
            &mut output,
            b"details_entry details",
            unsafe { detail.read() },
            depth + 2,
        );
    }
    append_close_tag(&mut output, b"</div>\n", depth + 1);
    append_close_tag(&mut output, b"</div>\n", depth);
    output
}

#[no_mangle]
pub unsafe extern "C" fn tg_export_html_story_entry_row(
    input: &StoryEntryRow,
    context: *mut c_void,
    write: Write,
) {
    let output = unsafe { render_row(&input.row, Some(input)) };
    unsafe { write(context, output.as_ptr(), output.len()) };
}

#[no_mangle]
pub unsafe extern "C" fn tg_export_html_audio_entry_row(
    input: &MediaEntryRow,
    context: *mut c_void,
    write: Write,
) {
    let output = unsafe { render_row(input, None) };
    unsafe { write(context, output.as_ptr(), output.len()) };
}
