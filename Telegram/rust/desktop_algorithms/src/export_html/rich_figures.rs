use super::{append_open_tag, Write};
use std::ffi::c_void;

const PHOTO: u8 = 0;
const VIDEO: u8 = 1;
const AUDIO: u8 = 2;
const FILE: u8 = 3;

#[repr(C)]
pub struct RichFigure {
    media_id: u64,
    webpage_id: u64,
    kind: u8,
    has_webpage_id: u8,
    autoplay: u8,
    looping: u8,
    spoiler: u8,
}

fn bool_attribute(value: u8) -> &'static [u8] {
    if value != 0 {
        b"true"
    } else {
        b"false"
    }
}

#[no_mangle]
pub unsafe extern "C" fn tg_export_html_open_rich_figure(
    input: &RichFigure,
    depth: u64,
    context: *mut c_void,
    write: Write,
) {
    let kind: &[u8] = match input.kind {
        PHOTO => b"photo",
        VIDEO => b"video",
        AUDIO => b"audio",
        FILE => b"file",
        _ => return,
    };
    let media_id = input.media_id.to_string();
    let webpage_id =
        (input.kind == PHOTO && input.has_webpage_id != 0).then(|| input.webpage_id.to_string());
    let attributes = [
        Some((
            b"class".as_slice(),
            b"rich_block rich_media_item".as_slice(),
        )),
        (input.kind == VIDEO).then_some((b"data-autoplay", bool_attribute(input.autoplay))),
        (input.kind != PHOTO).then_some((b"data-document-id", media_id.as_bytes())),
        (input.kind == VIDEO).then_some((b"data-loop", bool_attribute(input.looping))),
        (input.kind == PHOTO).then_some((b"data-photo-id", media_id.as_bytes())),
        Some((b"data-rich-kind", kind)),
        matches!(input.kind, PHOTO | VIDEO)
            .then_some((b"data-spoiler", bool_attribute(input.spoiler))),
        webpage_id
            .as_ref()
            .map(|id| (b"data-webpage-id".as_slice(), id.as_bytes())),
    ];
    let mut output = Vec::with_capacity(depth as usize + 192);
    append_open_tag(
        &mut output,
        b"figure",
        attributes.into_iter().flatten(),
        depth as usize,
        true,
        false,
    );
    unsafe { write(context, output.as_ptr(), output.len()) };
}
