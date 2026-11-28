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

#[repr(C)]
pub struct StorageEntry {
    hash: u64,
    key: Utf16,
    value: Utf16,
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

#[no_mangle]
pub unsafe extern "C" fn tdesktop_inline_storage_load(
    entries: *const StorageEntry,
    count: usize,
) -> *mut StorageState {
    let mut state = StorageState::default();
    for entry in unsafe { input_slice(entries, count) } {
        let bucket = state.buckets.entry(entry.hash).or_default();
        if bucket
            .iter()
            .any(|existing| units(&existing.key) == unsafe { entry.key.units() })
        {
            continue;
        }
        state.total += entry.key.size + entry.value.size;
        state.count += 1;
        bucket.push(Entry {
            key: unsafe { entry.key.copy_units() },
            value: unsafe { entry.value.copy_units() },
        });
    }
    Box::into_raw(Box::new(state))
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
        *value = Utf16 {
            data: entry
                .value
                .as_deref()
                .map_or(std::ptr::null(), |text| text.as_ptr()),
            size: units(&entry.value).len(),
        }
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
