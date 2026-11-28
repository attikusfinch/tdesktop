// This file is part of Telegram Desktop,
// the official desktop application for the Telegram messaging service.
//
// For license and copyright information please follow this link:
// https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL

use std::ffi::{c_char, c_void};
use std::slice;

const MAX_FILE_SIZE: i64 = 4000 * 1024 * 1024;
const MAX_RECORDS: i32 = 99_999;
const MAX_RESOLVE_PER_ATTEMPT: i32 = 100;
const DOCUMENT: i32 = 0;
const PHOTO: i32 = 1;

#[repr(C)]
pub struct Record {
    object_id: u64,
    started: i64,
    peer: u64,
    message: i64,
    access_hash: u64,
    size: u32,
    kind: i32,
    path: *const u16,
    path_length: usize,
}

#[repr(C)]
#[derive(Clone, Copy)]
pub struct ResolveEntry {
    peer: u64,
    access_hash: u64,
    message: i32,
}

// All buffers belong to the caller unless passed to a callback. Callback
// arguments are borrowed for that call only and must be copied immediately.
unsafe fn input<'a, T>(data: *const T, count: usize) -> &'a [T] {
    if count == 0 {
        &[]
    } else {
        unsafe { slice::from_raw_parts(data, count) }
    }
}

#[no_mangle]
pub unsafe extern "C" fn tdesktop_download_history_write(
    records: *const Record,
    count: usize,
    context: *mut c_void,
    write: extern "C" fn(*mut c_void, *const c_char, usize),
) {
    let mut bytes = Vec::new();
    bytes.extend((count as i32).to_be_bytes());
    // QDataStream Qt_5_1, big endian, with a byte length for UTF-16.
    for record in unsafe { input(records, count) } {
        bytes.extend(record.object_id.to_be_bytes());
        bytes.extend(record.kind.to_be_bytes());
        bytes.extend(record.started.to_be_bytes());
        bytes.extend(record.size.to_be_bytes());
        bytes.extend(record.peer.to_be_bytes());
        bytes.extend(record.message.to_be_bytes());
        bytes.extend(record.access_hash.to_be_bytes());
        if record.path.is_null() {
            bytes.extend(u32::MAX.to_be_bytes());
        } else {
            let Some(length) = record
                .path_length
                .checked_mul(2)
                .and_then(|length| u32::try_from(length).ok())
            else {
                // The legacy stream stops writing at the oversized field.
                break;
            };
            bytes.extend(length.to_be_bytes());
            for unit in unsafe { input(record.path, record.path_length) } {
                bytes.extend(unit.to_be_bytes());
            }
        }
    }
    write(context, bytes.as_ptr().cast(), bytes.len());
}

fn take<'a>(bytes: &mut &'a [u8], count: usize) -> Option<&'a [u8]> {
    let prefix = bytes.get(..count)?;
    *bytes = &bytes[count..];
    Some(prefix)
}

fn field<const N: usize>(bytes: &mut &[u8]) -> Option<[u8; N]> {
    take(bytes, N)?.try_into().ok()
}

fn read_record(bytes: &mut &[u8], path: &mut Vec<u16>) -> Option<Record> {
    let object_id = u64::from_be_bytes(field(bytes)?);
    let kind = i32::from_be_bytes(field(bytes)?);
    let started = i64::from_be_bytes(field(bytes)?);
    let size = u32::from_be_bytes(field(bytes)?);
    let peer = u64::from_be_bytes(field(bytes)?);
    let message = i64::from_be_bytes(field(bytes)?);
    let access_hash = u64::from_be_bytes(field(bytes)?);
    let length = u32::from_be_bytes(field(bytes)?);
    if length == 0
        || length % 2 != 0
        || !tdesktop_download_history_valid_size(i64::from(size))
        || !matches!(kind, DOCUMENT | PHOTO)
    {
        return None;
    }
    // Check the full byte range before allocating. The null-string marker
    // is odd and was rejected above, as null paths are empty in Qt.
    let units = take(bytes, length as usize)?.chunks_exact(2);
    path.clear();
    path.extend(units.map(|unit| u16::from_be_bytes([unit[0], unit[1]])));
    Some(Record {
        object_id,
        started,
        peer,
        message,
        access_hash,
        size,
        kind,
        path: path.as_ptr(),
        path_length: path.len(),
    })
}

#[no_mangle]
pub unsafe extern "C" fn tdesktop_download_history_read(
    bytes: *const c_char,
    size: usize,
    context: *mut c_void,
    read: extern "C" fn(*mut c_void, *const Record),
) -> bool {
    let mut bytes = unsafe { input(bytes.cast(), size) };
    let Some(count) = field(&mut bytes).map(i32::from_be_bytes) else {
        return false;
    };
    if !(1..=MAX_RECORDS).contains(&count) {
        return false;
    }
    let mut path = Vec::new();
    for _ in 0..count {
        let Some(record) = read_record(&mut bytes, &mut path) else {
            // The caller discards the prefix on failure.
            return false;
        };
        read(context, &record);
    }
    // Legacy streams ignore bytes past the declared records.
    true
}

#[no_mangle]
pub extern "C" fn tdesktop_download_history_valid_size(size: i64) -> bool {
    (1..=MAX_FILE_SIZE).contains(&size)
}

#[no_mangle]
pub extern "C" fn tdesktop_download_history_batch_size(needed: i32, sent: i32) -> i32 {
    needed
        .min(MAX_RESOLVE_PER_ATTEMPT)
        .saturating_sub(sent)
        .max(0)
}

#[no_mangle]
pub unsafe extern "C" fn tdesktop_download_history_group(
    entries: *const ResolveEntry,
    count: usize,
    context: *mut c_void,
    append: extern "C" fn(*mut c_void, *const ResolveEntry),
) {
    let mut entries = unsafe { input(entries, count) }.to_vec();
    // Preserve the newest-first order and duplicates inside each peer.
    entries.sort_by_key(|entry| entry.peer);
    for group in entries.chunk_by_mut(|a, b| a.peer == b.peer) {
        let access_hash = group
            .iter()
            .find(|entry| entry.access_hash != 0)
            .map_or(0, |entry| entry.access_hash);
        for entry in group {
            entry.access_hash = access_hash;
            append(context, entry);
        }
    }
}

#[no_mangle]
pub unsafe extern "C" fn tdesktop_download_history_matches(
    items: *const usize,
    count: usize,
    item: usize,
    indices: *mut usize,
) -> usize {
    let mut written = 0;
    for (index, &candidate) in unsafe { input(items, count) }.iter().enumerate() {
        if candidate == item {
            unsafe { indices.add(written).write(index) };
            written += 1;
        }
    }
    written
}

#[no_mangle]
pub unsafe extern "C" fn tdesktop_download_history_needs_generated(
    kind: i32,
    expected: u64,
    document: *const u64,
    photo: *const u64,
) -> bool {
    match kind {
        DOCUMENT => (unsafe { document.as_ref() }) != Some(&expected),
        PHOTO => (unsafe { photo.as_ref() }) != Some(&expected),
        _ => false,
    }
}
