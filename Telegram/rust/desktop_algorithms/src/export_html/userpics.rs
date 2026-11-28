use super::{append_escaped, append_open_tag, Bytes, Write};
use std::ffi::c_void;

#[repr(C)]
pub struct UserpicInput {
    image: Bytes,
    link: Bytes,
    first_initial: Bytes,
    last_initial: Bytes,
    tooltip: Bytes,
    depth: usize,
    pixel_size: i32,
    color_index: u8,
    has_image: bool,
    has_link: bool,
}

fn close_tag(output: &mut Vec<u8>, tag: &[u8], depth: usize) {
    output.push(b'\n');
    output.resize(output.len() + depth, b' ');
    output.extend_from_slice(tag);
}

#[no_mangle]
pub unsafe extern "C" fn tg_export_html_userpic(
    input: &UserpicInput,
    context: *mut c_void,
    write: Write,
) {
    let mut output = Vec::new();
    let depth = input.depth + usize::from(input.has_link);
    if input.has_link {
        append_open_tag(
            &mut output,
            b"a",
            [
                (b"class".as_slice(), b"userpic_link".as_slice()),
                (b"href".as_slice(), unsafe { input.link.read() }),
            ],
            input.depth,
            true,
            false,
        );
    }

    let size = format!("{}px", input.pixel_size);
    let geometry = format!("width: {size}; height: {size}");
    if input.has_image {
        append_open_tag(
            &mut output,
            b"img",
            [
                (b"class".as_slice(), b"userpic".as_slice()),
                (b"src".as_slice(), unsafe { input.image.read() }),
                (b"style".as_slice(), geometry.as_bytes()),
            ],
            depth,
            true,
            true,
        );
    } else {
        let class = format!("userpic userpic{}", u16::from(input.color_index) + 1);
        append_open_tag(
            &mut output,
            b"div",
            [
                (b"class".as_slice(), class.as_bytes()),
                (b"style".as_slice(), geometry.as_bytes()),
            ],
            depth,
            true,
            false,
        );
        let line_height = format!("line-height: {size}");
        let tooltip = unsafe { input.tooltip.read() };
        let attributes = [
            (b"class".as_slice(), b"initials".as_slice()),
            (b"style".as_slice(), line_height.as_bytes()),
            (b"title".as_slice(), tooltip),
        ];
        let count = 2 + usize::from(!tooltip.is_empty());
        append_open_tag(
            &mut output,
            b"div",
            attributes[..count].iter().copied(),
            depth + 1,
            true,
            false,
        );
        append_escaped(&mut output, unsafe { input.first_initial.read() });
        append_escaped(&mut output, unsafe { input.last_initial.read() });
        close_tag(&mut output, b"</div>\n", depth + 1);
        close_tag(&mut output, b"</div>\n", depth);
    }

    if input.has_link {
        close_tag(&mut output, b"</a>\n", input.depth);
    }
    unsafe { write(context, output.as_ptr(), output.len()) };
}
