// This file is part of Telegram Desktop.
// See LEGAL for license and copyright information.

use std::{collections::BTreeMap, ffi::c_void, slice};

const MAX_STORAGE_SIZE: usize = 5 << 20;

#[repr(C)]
#[derive(Clone, Copy)]
pub struct Utf16 {
    data: *const u16,
    size: usize,
}

impl Utf16 {
    unsafe fn units(&self) -> &[u16] {
        if self.size == 0 {
            &[]
        } else {
            unsafe { slice::from_raw_parts(self.data, self.size) }
        }
    }

    unsafe fn copy_units(self) -> Option<Box<[u16]>> {
        if self.data.is_null() {
            None
        } else {
            Some(unsafe { self.units() }.into())
        }
    }
}

fn units(text: &Option<Box<[u16]>>) -> &[u16] {
    text.as_deref().unwrap_or_default()
}

impl Utf16 {
    fn borrowed(text: &Option<Box<[u16]>>) -> Self {
        Self {
            data: text
                .as_deref()
                .map_or(std::ptr::null(), |text| text.as_ptr()),
            size: units(text).len(),
        }
    }
}

struct Reader<'a>(&'a [u8]);

impl<'a> Reader<'a> {
    fn take(&mut self, size: usize) -> Option<&'a [u8]> {
        let (prefix, rest) = self.0.split_at_checked(size)?;
        self.0 = rest;
        Some(prefix)
    }

    fn u32(&mut self) -> Option<u32> {
        Some(u32::from_be_bytes(self.take(4)?.try_into().ok()?))
    }

    fn u64(&mut self) -> Option<u64> {
        Some(u64::from_be_bytes(self.take(8)?.try_into().ok()?))
    }

    fn count(&mut self, max: usize, minimum_record_size: usize) -> Option<usize> {
        let count = self.u32()? as usize;
        (count <= max && count <= self.0.len() / minimum_record_size).then_some(count)
    }

    fn string(&mut self) -> Option<Option<Box<[u16]>>> {
        let size = self.u32()?;
        if size == u32::MAX {
            return Some(None);
        }
        if size % 2 != 0 {
            return None;
        }
        let bytes = self.take(size as usize)?;
        Some(Some(
            bytes
                .chunks_exact(2)
                .map(|pair| u16::from_be_bytes([pair[0], pair[1]]))
                .collect(),
        ))
    }
}

struct Entry {
    key: Option<Box<[u16]>>,
    value: Option<Box<[u16]>>,
}

#[derive(Default)]
pub struct StorageState {
    buckets: BTreeMap<u64, Vec<Entry>>,
    count: usize,
    total: usize,
}

#[repr(u8)]
pub enum StorageChange {
    Unchanged,
    Rejected,
    Changed,
    Emptied,
}

type WriteBytes = unsafe extern "C" fn(*mut c_void, *const u8, usize);

unsafe fn input_slice<'a, T>(data: *const T, count: usize) -> &'a [T] {
    if count == 0 {
        &[]
    } else {
        unsafe { slice::from_raw_parts(data, count) }
    }
}

type HashKey = unsafe extern "C" fn(Utf16) -> u64;

fn decode_storage(mut reader: Reader<'_>, hash_key: HashKey) -> Option<StorageState> {
    let mut state = StorageState::default();
    for _ in 0..reader.count(MAX_STORAGE_SIZE, 8)? {
        let key = reader.string()?;
        let value = reader.string()?;
        let hash = unsafe { hash_key(Utf16::borrowed(&key)) };
        let bucket = state.buckets.entry(hash).or_default();
        if bucket.iter().any(|entry| units(&entry.key) == units(&key)) {
            continue;
        }
        state.total += units(&key).len() + units(&value).len();
        state.count += 1;
        bucket.push(Entry { key, value });
    }
    reader.0.is_empty().then_some(state)
}

#[no_mangle]
pub unsafe extern "C" fn tdesktop_inline_storage_deserialize(
    data: *const u8,
    size: usize,
    hash_key: HashKey,
) -> *mut StorageState {
    let reader = Reader(unsafe { input_slice(data, size) });
    decode_storage(reader, hash_key)
        .map_or(std::ptr::null_mut(), |state| Box::into_raw(Box::new(state)))
}

#[no_mangle]
pub extern "C" fn tdesktop_inline_storage_new() -> *mut StorageState {
    Box::into_raw(Box::new(StorageState::default()))
}

#[no_mangle]
pub unsafe extern "C" fn tdesktop_inline_storage_drop(state: *mut StorageState) {
    unsafe { drop(Box::from_raw(state)) };
}

#[no_mangle]
pub unsafe extern "C" fn tdesktop_inline_storage_write(
    state: *mut StorageState,
    hash: u64,
    key: Utf16,
    value: *const Utf16,
) -> StorageChange {
    let state = unsafe { &mut *state };
    let value = unsafe { value.as_ref() };
    let bucket = state.buckets.get(&hash);
    let index = bucket.and_then(|bucket| {
        bucket
            .iter()
            .position(|entry| units(&entry.key) == unsafe { key.units() })
    });
    let old_size = bucket.zip(index).map_or(0, |(bucket, index)| {
        key.size + units(&bucket[index].value).len()
    });
    let total = state.total - old_size + value.map_or(0, |text| key.size + text.size);
    if index.is_none() && value.is_none() {
        return StorageChange::Unchanged;
    }
    if total > MAX_STORAGE_SIZE {
        return StorageChange::Rejected;
    }
    state.total = total;
    let bucket = state.buckets.entry(hash).or_default();
    if let Some(index) = index {
        if let Some(value) = value {
            bucket[index].value = unsafe { value.copy_units() };
        } else {
            bucket.remove(index);
            state.count -= 1;
            if bucket.is_empty() {
                state.buckets.remove(&hash);
            }
            if state.buckets.is_empty() {
                return StorageChange::Emptied;
            }
        }
    } else if let Some(value) = value {
        bucket.push(Entry {
            key: unsafe { key.copy_units() },
            value: unsafe { value.copy_units() },
        });
        state.count += 1;
    }
    StorageChange::Changed
}

#[no_mangle]
pub unsafe extern "C" fn tdesktop_inline_storage_read(
    state: *const StorageState,
    hash: u64,
    key: Utf16,
    value: *mut Utf16,
) -> bool {
    let state = unsafe { &*state };
    let Some(entry) = state.buckets.get(&hash).and_then(|bucket| {
        bucket
            .iter()
            .find(|entry| units(&entry.key) == unsafe { key.units() })
    }) else {
        return false;
    };
    unsafe {
        *value = Utf16::borrowed(&entry.value);
    };
    true
}

fn write_string(bytes: &mut Vec<u8>, text: Option<&[u16]>) {
    if let Some(text) = text {
        bytes.extend_from_slice(&((text.len() * 2) as u32).to_be_bytes());
        for unit in text {
            bytes.extend_from_slice(&unit.to_be_bytes());
        }
    } else {
        bytes.extend_from_slice(&u32::MAX.to_be_bytes());
    }
}

#[no_mangle]
pub unsafe extern "C" fn tdesktop_inline_storage_serialize(
    state: *const StorageState,
    context: *mut c_void,
    write: WriteBytes,
) {
    let state = unsafe { &*state };
    let mut bytes = Vec::with_capacity(4 + state.count * 8 + state.total * 2);
    bytes.extend_from_slice(&(state.count as u32).to_be_bytes());
    for entry in state.buckets.values().flatten() {
        write_string(&mut bytes, entry.key.as_deref());
        write_string(&mut bytes, entry.value.as_deref());
    }
    unsafe { write(context, bytes.as_ptr(), bytes.len()) };
}

#[repr(C)]
pub struct Progress {
    total: u64,
    ready: u64,
    loading: bool,
    persist: bool,
}

fn complete(total: u64, ready: u64) -> bool {
    total > 0 && total == ready
}

#[no_mangle]
pub extern "C" fn tdesktop_inline_download_progress(
    current_total: u64,
    current_ready: u64,
    previous_total: u64,
    previous_ready: u64,
    total: u64,
    ready: u64,
    loading: bool,
) -> Progress {
    let total_mask = u64::MAX >> 1;
    let mut next_total =
        current_total.wrapping_add(total.wrapping_sub(previous_total)) & total_mask;
    let mut next_ready = current_ready.wrapping_add(ready.wrapping_sub(previous_ready));
    if current_total == current_ready
        && current_ready != 0
        && next_ready >= current_ready
        && next_total >= current_ready
    {
        next_ready -= current_ready;
        next_total -= current_ready;
    }
    Progress {
        total: next_total,
        ready: next_ready,
        loading: loading || next_ready < next_total,
        persist: complete(total, ready),
    }
}

#[repr(C)]
pub struct Download {
    url: Utf16,
    path: Utf16,
    total: u64,
    ready: u64,
}

#[repr(C)]
pub struct DownloadBot {
    id: u64,
    count: usize,
}

#[no_mangle]
pub unsafe extern "C" fn tdesktop_inline_downloads_serialize(
    bots: *const DownloadBot,
    bot_count: usize,
    entries: *const Download,
    entry_count: usize,
    context: *mut c_void,
    write: WriteBytes,
) {
    let mut entries = unsafe { input_slice(entries, entry_count) };
    let mut bytes = Vec::new();
    bytes.extend_from_slice(&1u32.to_be_bytes());
    bytes.extend_from_slice(&(bot_count as u32).to_be_bytes());
    for bot in unsafe { input_slice(bots, bot_count) } {
        bytes.extend_from_slice(&bot.id.to_be_bytes());
        let count_offset = bytes.len();
        bytes.extend_from_slice(&0u32.to_be_bytes());
        let (group, rest) = entries.split_at(bot.count);
        entries = rest;
        let mut count = 0u32;
        for entry in group
            .iter()
            .filter(|entry| complete(entry.total, entry.ready))
        {
            for text in [entry.url, entry.path] {
                let units = (!text.data.is_null()).then(|| unsafe { text.units() });
                write_string(&mut bytes, units);
            }
            bytes.extend_from_slice(&entry.total.to_be_bytes());
            count += 1;
        }
        bytes[count_offset..count_offset + 4].copy_from_slice(&count.to_be_bytes());
    }
    unsafe { write(context, bytes.as_ptr(), bytes.len()) };
}

type ReadDownloads = unsafe extern "C" fn(*mut c_void, u64, *const Download, usize) -> bool;

fn decode_downloads(
    mut reader: Reader<'_>,
    context: *mut c_void,
    read: ReadDownloads,
) -> Option<()> {
    if reader.u32()? != 1 {
        return None;
    }
    let mut strings = Vec::new();
    let mut entries = Vec::new();
    let bot_count = reader.count(4096, 12)?;
    for index in 0..bot_count {
        let id = reader.u64()?;
        let count = reader.u32()? as usize;
        if count > 16384 {
            return None;
        }
        entries.clear();
        strings.clear();
        for _ in 0..count {
            // Older writers counted unfinished downloads but omitted their records.
            if index + 1 == bot_count && reader.0.is_empty() {
                break;
            }
            let url = reader.string()?;
            let path = reader.string()?;
            let total = reader.u64()?;
            if total == 0 || total > (i64::MAX as u64) {
                return None;
            }
            entries.push(Download {
                url: Utf16::borrowed(&url),
                path: Utf16::borrowed(&path),
                total,
                ready: total,
            });
            strings.push((url, path));
        }
        if !unsafe { read(context, id, entries.as_ptr(), entries.len()) } {
            return None;
        }
    }
    reader.0.is_empty().then_some(())
}

#[no_mangle]
pub unsafe extern "C" fn tdesktop_inline_downloads_deserialize(
    data: *const u8,
    size: usize,
    context: *mut c_void,
    read: ReadDownloads,
) -> bool {
    let reader = Reader(unsafe { input_slice(data, size) });
    decode_downloads(reader, context, read).is_some()
}
