use std::ffi::c_void;

use super::{borrowed, Bytes};

#[repr(C)]
pub struct SavedContactInput {
    first_name: Bytes,
    last_name: Bytes,
    phone: Bytes,
    date: Bytes,
    user_id: u64,
}

#[repr(C)]
pub struct FrequentContactInput {
    first_name: Bytes,
    last_name: Bytes,
    rating: Bytes,
    is_self: bool,
}

#[repr(C)]
pub struct ContactEntry {
    first_name: Bytes,
    last_name: Bytes,
    fallback_name: Bytes,
    details: Bytes,
    info: Bytes,
    tooltip: Bytes,
}

type WriteContactEntry = unsafe extern "C" fn(*mut c_void, usize, *const ContactEntry);

fn span(value: &[u8]) -> Bytes {
    Bytes {
        data: value.as_ptr(),
        size: value.len(),
    }
}

#[no_mangle]
pub unsafe extern "C" fn tg_export_html_saved_contact_entries(
    rows: *const SavedContactInput,
    count: usize,
    id_mask: u64,
    context: *mut c_void,
    write: WriteContactEntry,
) {
    for (index, row) in unsafe { borrowed(rows, count) }.iter().enumerate() {
        let tooltip = if row.user_id == 0 {
            String::new()
        } else {
            format!("ID: {}", row.user_id & id_mask)
        };
        unsafe {
            write(
                context,
                index,
                &ContactEntry {
                    first_name: span(row.first_name.read()),
                    last_name: span(row.last_name.read()),
                    fallback_name: span(b"Deleted Account"),
                    details: span(row.phone.read()),
                    info: span(row.date.read()),
                    tooltip: span(tooltip.as_bytes()),
                },
            );
        }
    }
}

#[no_mangle]
pub unsafe extern "C" fn tg_export_html_frequent_contact_entries(
    rows: *const FrequentContactInput,
    count: usize,
    category: u8,
    context: *mut c_void,
    write: WriteContactEntry,
) {
    let category: &[u8] = match category {
        0 => b"people",
        1 => b"inline bots",
        2 => b"calls",
        _ => return,
    };
    for (index, row) in unsafe { borrowed(rows, count) }.iter().enumerate() {
        let (first_name, last_name) = if row.is_self {
            (span(b"Saved messages"), span(b""))
        } else {
            unsafe { (span(row.first_name.read()), span(row.last_name.read())) }
        };
        let rating = [b"Rating: ".as_slice(), unsafe { row.rating.read() }].concat();
        unsafe {
            write(
                context,
                index,
                &ContactEntry {
                    first_name,
                    last_name,
                    fallback_name: span(b"Deleted Account"),
                    details: span(&rating),
                    info: span(category),
                    tooltip: span(b""),
                },
            );
        }
    }
}
