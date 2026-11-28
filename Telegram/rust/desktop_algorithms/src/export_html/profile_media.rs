use super::Bytes;
use std::{borrow::Cow, ffi::c_void};

#[repr(C)]
pub struct ProfileMediaInput {
    path: Bytes,
    size: Bytes,
    expires: Bytes,
    title: Bytes,
    filename: Bytes,
    performer: Bytes,
    skip_reason: u32,
    pinned: bool,
}

#[repr(C)]
pub struct ProfileMediaEntry {
    path: Bytes,
    name: Bytes,
    info: Bytes,
    details: *const Bytes,
    detail_count: usize,
}

type ReadRow = unsafe extern "C" fn(*mut c_void, usize, *mut ProfileMediaInput) -> bool;
type WriteRow = unsafe extern "C" fn(*mut c_void, usize, *const ProfileMediaEntry);

fn span(value: &[u8]) -> Bytes {
    Bytes {
        data: value.as_ptr(),
        size: value.len(),
    }
}

fn file_status<'a>(reason: u32, size: &'a [u8], noun: &[u8]) -> Cow<'a, [u8]> {
    let suffix: &[u8] = match reason {
        1 => b" unavailable, please try again later)",
        2 => b" not included. Change data exporting settings to download.)",
        3 => b" exceeds maximum size. Change data exporting settings to download.)",
        _ => return Cow::Borrowed(size),
    };
    Cow::Owned([b"(".as_slice(), noun, suffix].concat())
}

fn or_default<'a>(value: &'a [u8], fallback: &'a [u8]) -> &'a [u8] {
    if value.is_empty() {
        fallback
    } else {
        value
    }
}

#[no_mangle]
pub unsafe extern "C" fn tg_export_html_profile_media_entries(
    kind: u32,
    count: usize,
    context: *mut c_void,
    read: ReadRow,
    write: WriteRow,
) {
    let (noun, unavailable): (&[u8], &[u8]) = match kind {
        0 => (b"Photo", b"Photo unavailable"),
        1 => (b"Story", b"Story unavailable"),
        2 => (b"File", b"File unavailable"),
        _ => return,
    };
    for index in 0..count {
        let mut row = ProfileMediaInput {
            path: span(b""),
            size: span(b""),
            expires: span(b""),
            title: span(b""),
            filename: span(b""),
            performer: span(b""),
            skip_reason: 0,
            pinned: false,
        };
        if !unsafe { read(context, index, &mut row) } {
            continue;
        }
        let path = unsafe { row.path.read() };
        let status = file_status(row.skip_reason, unsafe { row.size.read() }, noun);
        let expires = if row.expires.data.is_null() {
            Vec::new()
        } else {
            [b"Expiring: ".as_slice(), unsafe { row.expires.read() }].concat()
        };
        let info = if kind == 2 {
            let title = or_default(unsafe { row.title.read() }, unsafe { row.filename.read() });
            [
                or_default(unsafe { row.performer.read() }, b"Unknown Artist"),
                b" - ",
                or_default(title, b"Unknown Track"),
            ]
            .concat()
        } else {
            Vec::new()
        };
        let mut details = [span(b""), span(b""), span(b"")];
        let mut count = 0;
        if row.pinned {
            details[count] = span(b"Saved to Profile");
            count += 1;
        }
        if !expires.is_empty() {
            details[count] = span(&expires);
            count += 1;
        }
        details[count] = span(&status);
        unsafe {
            write(
                context,
                index,
                &ProfileMediaEntry {
                    path: span(path),
                    name: span(or_default(path, unavailable)),
                    info: span(&info),
                    details: details.as_ptr(),
                    detail_count: count + 1,
                },
            );
        }
    }
}
