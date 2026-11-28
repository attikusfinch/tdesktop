use std::ffi::c_void;

use super::{append_object, borrow, item_start, Bytes, Value, Write};

#[repr(C)]
pub struct UserpicSliceItem {
    date: Bytes,
    date_unixtime: Bytes,
    path: Bytes,
    skip_reason: u8,
}

#[repr(C)]
pub struct StorySliceItem {
    date: Bytes,
    date_unixtime: Bytes,
    expires: Bytes,
    expires_unixtime: Bytes,
    path: Bytes,
    skip_reason: u8,
    pinned: u8,
}

fn bytes(value: &Bytes) -> &[u8] {
    unsafe { borrow(value.data, value.size) }
}

fn date_fields<'a>(date: &'a Bytes, unixtime: &'a Bytes) -> [Value<'a>; 2] {
    let unixtime = bytes(unixtime);
    if unixtime.is_empty() {
        [Value::Raw(b""), Value::Raw(b"")]
    } else {
        [Value::String(bytes(date)), Value::String(unixtime)]
    }
}

fn photo_path(path: &Bytes, skip_reason: u8) -> Value<'_> {
    Value::String(match skip_reason {
        1 => b"(Photo unavailable, please try again later)",
        2 => b"(Photo exceeds maximum size. Change data exporting settings to download.)",
        3 => b"(Photo not included. Change data exporting settings to download.)",
        _ => bytes(path),
    })
}

#[no_mangle]
pub unsafe extern "C" fn desktop_export_json_userpics_slice(
    items: *const UserpicSliceItem,
    count: usize,
    depth: usize,
    had_item: u8,
    write: Write,
    context: *mut c_void,
) {
    let items = unsafe { borrow(items, count) };
    let mut output = Vec::new();
    for (index, item) in items.iter().enumerate() {
        item_start(&mut output, depth, had_item != 0 || index != 0);
        let [date, date_unixtime] = date_fields(&item.date, &item.date_unixtime);
        let fields: [(&[u8], Value<'_>); 3] = [
            (b"date", date),
            (b"date_unixtime", date_unixtime),
            (b"photo", photo_path(&item.path, item.skip_reason)),
        ];
        append_object(&mut output, depth, fields);
    }
    write(context, output.as_ptr(), output.len());
}

#[no_mangle]
pub unsafe extern "C" fn desktop_export_json_stories_slice(
    items: *const StorySliceItem,
    count: usize,
    depth: usize,
    had_item: u8,
    write: Write,
    context: *mut c_void,
) {
    let items = unsafe { borrow(items, count) };
    let mut output = Vec::new();
    for (index, item) in items.iter().enumerate() {
        item_start(&mut output, depth, had_item != 0 || index != 0);
        let [date, date_unixtime] = date_fields(&item.date, &item.date_unixtime);
        let [expires, expires_unixtime] = date_fields(&item.expires, &item.expires_unixtime);
        let pinned = Value::Raw(if item.pinned != 0 { b"true" } else { b"false" });
        let fields: [(&[u8], Value<'_>); 6] = [
            (b"date", date),
            (b"date_unixtime", date_unixtime),
            (b"expires", expires),
            (b"expires_unixtime", expires_unixtime),
            (b"pinned", pinned),
            (b"media", photo_path(&item.path, item.skip_reason)),
        ];
        append_object(&mut output, depth, fields);
    }
    write(context, output.as_ptr(), output.len());
}
