use super::{append_close_tag, append_open_tag, open_div, Bytes, Write};
use std::ffi::c_void;

#[repr(C)]
pub struct LinkedMediaInput {
    link: Bytes,
    thumb: Bytes,
    style: Bytes,
    duration: Bytes,
    depth: usize,
    kind: u32,
}

#[no_mangle]
pub unsafe extern "C" fn tg_export_html_linked_media(
    input: &LinkedMediaInput,
    context: *mut c_void,
    write: Write,
) {
    let (wrapper, image): (&[u8], &[u8]) = match input.kind {
        0 => (b"sticker_wrap clearfix pull_left", b"sticker"),
        1 => (b"animated_wrap clearfix pull_left", b"animated"),
        2 => (b"video_file_wrap clearfix pull_left", b"video_file"),
        3 => (b"photo_wrap clearfix pull_left", b"photo"),
        _ => return,
    };

    let mut output = Vec::new();
    let depth = input.depth;
    open_div(&mut output, b"media_wrap clearfix", depth);
    append_open_tag(
        &mut output,
        b"a",
        [
            (b"class".as_slice(), wrapper),
            (b"href".as_slice(), unsafe { input.link.read() }),
        ],
        depth + 1,
        true,
        false,
    );

    let content_depth = depth + 2;
    match input.kind {
        1 => {
            open_div(&mut output, b"video_play_bg", content_depth);
            open_div(&mut output, b"gif_play", content_depth + 1);
            output.extend_from_slice(b"GIF");
            append_close_tag(&mut output, b"</div>\n", content_depth + 1);
            append_close_tag(&mut output, b"</div>\n", content_depth);
        }
        2 => {
            open_div(&mut output, b"video_play_bg", content_depth);
            open_div(&mut output, b"video_play", content_depth + 1);
            append_close_tag(&mut output, b"</div>\n", content_depth + 1);
            append_close_tag(&mut output, b"</div>\n", content_depth);
            open_div(&mut output, b"video_duration", content_depth);
            output.extend_from_slice(unsafe { input.duration.read() });
            append_close_tag(&mut output, b"</div>\n", content_depth);
        }
        _ => {}
    }

    append_open_tag(
        &mut output,
        b"img",
        [
            (b"class".as_slice(), image),
            (b"src".as_slice(), unsafe { input.thumb.read() }),
            (b"style".as_slice(), unsafe { input.style.read() }),
        ],
        content_depth,
        true,
        true,
    );
    append_close_tag(&mut output, b"</a>\n", depth + 1);
    append_close_tag(&mut output, b"</div>\n", depth);
    unsafe { write(context, output.as_ptr(), output.len()) };
}
