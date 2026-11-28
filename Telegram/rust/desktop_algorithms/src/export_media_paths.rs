use std::ffi::c_void;
use std::slice;

#[repr(C)]
pub struct Text {
    data: *const u16,
    size: i64,
}

impl Text {
    unsafe fn units(&self) -> &[u16] {
        if self.size == 0 {
            &[]
        } else {
            unsafe { slice::from_raw_parts(self.data, self.size as usize) }
        }
    }
}

type Write = extern "C" fn(*mut c_void, *const u16, i64);

#[repr(u32)]
#[derive(Clone, Copy)]
pub enum Name {
    Supplied,
    Photo,
    Story,
    Voice,
    Video,
    File,
    Contact,
}

#[repr(u32)]
enum Folder {
    Video,
    Animation,
    Sticker,
    Voice,
    RoundVideo,
    File,
}

#[repr(C)]
pub struct DocumentPlan {
    name: Name,
    folder: Folder,
}

#[no_mangle]
pub extern "C" fn desktop_export_media_document_plan(flags: u32) -> DocumentPlan {
    const VIDEO: u32 = 1;
    const ANIMATED: u32 = 2;
    const STICKER: u32 = 4;
    const VOICE: u32 = 8;
    const ROUND_VIDEO: u32 = 16;
    const SUPPLIED: u32 = 32;

    let name = if flags & SUPPLIED != 0 {
        Name::Supplied
    } else if flags & VOICE != 0 {
        Name::Voice
    } else if flags & VIDEO != 0 {
        Name::Video
    } else {
        Name::File
    };
    let folder = if flags & VIDEO != 0 {
        Folder::Video
    } else if flags & ANIMATED != 0 {
        Folder::Animation
    } else if flags & STICKER != 0 {
        Folder::Sticker
    } else if flags & VOICE != 0 {
        Folder::Voice
    } else if flags & ROUND_VIDEO != 0 {
        Folder::RoundVideo
    } else {
        Folder::File
    };
    DocumentPlan { name, folder }
}

#[no_mangle]
pub unsafe extern "C" fn desktop_export_media_indexed_name(
    name: Name,
    index: i32,
    date: Text,
    extension: Text,
    write: Write,
    context: *mut c_void,
) {
    let (prefix, default_extension) = match name {
        Name::Photo => ("photo_", ".jpg"),
        Name::Story => ("story_", ""),
        Name::Voice => ("audio_", ".ogg"),
        Name::Video => ("video_", ".mov"),
        Name::File => ("file_", ".unknown"),
        Name::Contact => ("contacts/contact_", ".vcard"),
        Name::Supplied => unreachable!(),
    };
    let date = unsafe { date.units() };
    let extension = unsafe { extension.units() };
    let mut result: Vec<u16> = prefix.encode_utf16().collect();
    result.extend(index.to_string().encode_utf16());
    result.extend_from_slice(date);
    if extension.is_empty() {
        result.extend(default_extension.encode_utf16());
    } else if matches!(name, Name::Video | Name::File) {
        result.extend(
            extension
                .iter()
                .copied()
                .filter(|&unit| unit != u16::from(b'*')),
        );
    } else {
        result.extend_from_slice(extension);
    }
    write(context, result.as_ptr(), result.len() as i64);
}

#[no_mangle]
pub unsafe extern "C" fn desktop_export_media_collision_name(
    path: Text,
    attempt: i32,
    split_at_dot: u8,
    write: Write,
    context: *mut c_void,
) {
    let path = unsafe { path.units() };
    let split = if split_at_dot != 0 {
        path.iter()
            .position(|&unit| unit == u16::from(b'.'))
            .unwrap_or(path.len())
    } else {
        path.len()
    };
    let mut result = path[..split].to_vec();
    if attempt != 0 {
        result.extend(format!(" ({attempt})").encode_utf16());
    }
    result.extend_from_slice(&path[split..]);
    write(context, result.as_ptr(), result.len() as i64);
}
