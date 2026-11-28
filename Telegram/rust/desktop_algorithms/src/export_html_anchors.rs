use std::collections::HashMap;
use std::fmt::Write;
use std::slice;

const DIRECT_BYTES: usize = 72;
const PREFIX_BYTES: usize = 48;
const BASE64_URL: &[u8; 64] = b"ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789-_";

#[repr(C)]
pub struct Entry {
    bytes: *const u8,
    size: u32,
    fragment: u32,
    digest: [u8; 8],
}

#[derive(Clone, Copy)]
#[repr(C)]
pub struct Id {
    size: u32,
    bytes: [u8; 140],
}

impl Entry {
    fn bytes(&self) -> &[u8] {
        if self.size == 0 {
            return &[];
        }
        unsafe { slice::from_raw_parts(self.bytes, self.size as usize) }
    }
}

impl Id {
    fn new(value: &str) -> Self {
        let mut result = Self {
            size: value.len() as u32,
            bytes: [0; 140],
        };
        result.bytes[..value.len()].copy_from_slice(value.as_bytes());
        result
    }
}

fn anchor_token(name: &[u8], digest: &[u8; 8]) -> String {
    if name.is_empty() {
        return String::from("empty");
    }
    let long = name.len() > DIRECT_BYTES;
    let prefix = if long { &name[..PREFIX_BYTES] } else { name };
    let mut token = String::new();
    for chunk in prefix.chunks(3) {
        let first = chunk[0];
        let second = chunk.get(1).copied().unwrap_or_default();
        let third = chunk.get(2).copied().unwrap_or_default();
        token.push(BASE64_URL[(first >> 2) as usize] as char);
        token.push(BASE64_URL[(((first & 3) << 4) | (second >> 4)) as usize] as char);
        if chunk.len() >= 2 {
            token.push(BASE64_URL[(((second & 15) << 2) | (third >> 6)) as usize] as char);
        }
        if chunk.len() == 3 {
            token.push(BASE64_URL[(third & 63) as usize] as char);
        }
    }
    if long {
        token.push('-');
        for byte in digest {
            write!(token, "{byte:02x}").unwrap();
        }
    }
    token
}

#[unsafe(no_mangle)]
pub unsafe extern "C" fn tg_export_html_resolve_anchors(
    entries: *const Entry,
    count: u32,
    message_id: i32,
    ids: *mut Id,
) {
    if count == 0 {
        return;
    }
    let entries = unsafe { slice::from_raw_parts(entries, count as usize) };
    let ids = unsafe { slice::from_raw_parts_mut(ids, count as usize) };
    let mut occurrences = HashMap::new();
    let mut first = HashMap::new();
    for (index, entry) in entries.iter().enumerate() {
        if entry.fragment != 0 {
            continue;
        }
        let name = entry.bytes();
        let token = anchor_token(name, &entry.digest);
        let mut value = format!("rich-message-{message_id}-anchor-{token}");
        let occurrence = occurrences.entry(token).or_insert(0u32);
        *occurrence += 1;
        if *occurrence > 1 {
            write!(value, "-{occurrence}").unwrap();
        }
        ids[index] = Id::new(&value);
        first.entry(name).or_insert(index);
    }
    for (index, entry) in entries.iter().enumerate() {
        if entry.fragment == 0 {
            continue;
        }
        ids[index] = entry
            .bytes()
            .strip_prefix(b"#")
            .and_then(|name| first.get(name))
            .map_or_else(|| Id::new(""), |&anchor| ids[anchor]);
    }
}
