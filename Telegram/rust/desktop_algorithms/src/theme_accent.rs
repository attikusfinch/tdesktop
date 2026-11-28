use crate::theme_palette_editor::td_theme_palette_editor_read_color;
use std::{collections::HashMap, slice};

#[repr(C)]
#[derive(Clone, Copy)]
pub struct Bytes {
    data: *const u8,
    size: usize,
}

impl Bytes {
    unsafe fn as_slice(&self) -> &[u8] {
        if self.size == 0 {
            &[]
        } else {
            unsafe { slice::from_raw_parts(self.data, self.size) }
        }
    }
}

#[repr(C)]
pub struct Row {
    name: Bytes,
    value: Bytes,
    fallback: Bytes,
}

#[repr(C)]
pub struct Slot {
    raw: u32,
    leaf: i32,
    write_key: u8,
}

#[repr(C)]
#[derive(Clone, Copy)]
pub struct Leaf {
    rule: i32,
    raw: u32,
}

#[repr(C)]
pub struct Pair {
    over: i32,
    under: i32,
}

#[repr(C)]
#[derive(Clone, Copy)]
pub struct Entry {
    kind: i32,
    raw: u32,
}

#[derive(Clone, Copy)]
struct Source {
    leaf: Leaf,
    loaded: bool,
    dependent: bool,
}

type Index = extern "C" fn(*const u8, usize) -> i32;
type Hue = extern "C" fn(u32) -> i32;

fn hex_value(value: &[u8]) -> bool {
    matches!(value.len(), 7 | 9) && value[0] == b'#'
}

fn parse_hex(value: &[u8]) -> Option<u32> {
    let hex = &value[1..];
    let mut rgba = [0; 4];
    unsafe { td_theme_palette_editor_read_color(hex.as_ptr(), hex.len(), rgba.as_mut_ptr()) }
        .then(|| u32::from_le_bytes(rgba))
}

fn lookup(index: Index, name: &[u8]) -> Option<usize> {
    usize::try_from(index(name.as_ptr(), name.len())).ok()
}

#[no_mangle]
pub unsafe extern "C" fn td_theme_accent_recipe(
    defaults: *const Row,
    count: usize,
    overrides: *const Row,
    override_count: usize,
    contrast: *const Pair,
    contrast_count: usize,
    rules: *const u8,
    base_hue: i32,
    threshold: i32,
    index: Index,
    hue: Hue,
    slots: *mut Slot,
    leaves: *mut Leaf,
) -> usize {
    let defaults = unsafe { slice::from_raw_parts(defaults, count) };
    let overrides = if override_count == 0 {
        &[]
    } else {
        unsafe { slice::from_raw_parts(overrides, override_count) }
    };
    let contrast = unsafe { slice::from_raw_parts(contrast, contrast_count) };
    let rules = unsafe { slice::from_raw_parts(rules, count) };
    let slots = unsafe { slice::from_raw_parts_mut(slots, count) };
    let leaves = unsafe { slice::from_raw_parts_mut(leaves, count) };
    let mut raw_defaults = vec![0x00ff_ffff, 0xffff_ffff];
    let mut fallbacks = vec![None; count];
    for (slot, row) in defaults.iter().enumerate().skip(2) {
        let value = unsafe { row.value.as_slice() };
        let raw = if hex_value(value) {
            let fallback = unsafe { row.fallback.as_slice() };
            if !fallback.is_empty() {
                fallbacks[slot] = lookup(index, fallback);
            }
            parse_hex(value).expect("valid generated palette color")
        } else {
            let from = lookup(index, value).expect("generated palette reference");
            fallbacks[slot] = Some(from);
            raw_defaults[from]
        };
        raw_defaults.push(raw);
    }

    // Each successful literal assignment creates a new leaf, even when the
    // same slot was already loaded. References can retain the previous leaf.
    let mut sources = Vec::new();
    let mut slot_sources = vec![None; count];
    let mut unsupported = HashMap::new();
    let source_for = |slot: usize, raw, loaded| Source {
        leaf: Leaf {
            rule: slot as i32,
            raw,
        },
        loaded,
        dependent: slot != 0
            && rules[slot] & 1 == 0
            && (rules[slot] & 2 != 0 || (hue(raw) - base_hue).abs() < threshold),
    };
    for row in overrides {
        let name = unsafe { row.name.as_slice() };
        let value = unsafe { row.value.as_slice() };
        let value = unsupported.get(value).copied().unwrap_or(value);
        let slot = lookup(index, name);
        if hex_value(value) {
            if let Some(raw) = parse_hex(value) {
                if let Some(slot) = slot {
                    slot_sources[slot] = Some(sources.len());
                    sources.push(source_for(slot, raw, true));
                } else {
                    unsupported.insert(name, value);
                }
            }
        } else if let Some(slot) = slot {
            if let Some(source) = lookup(index, value).and_then(|from| slot_sources[from]) {
                slot_sources[slot] = Some(source);
            }
        } else {
            unsupported.insert(name, value);
        }
    }
    // Finish in palette index order. Created defaults cannot serve as fallbacks.
    for slot in 0..count {
        if slot_sources[slot].is_none() {
            let fallback = fallbacks[slot]
                .and_then(|from| slot_sources[from])
                .filter(|&source| sources[source].loaded);
            slot_sources[slot] = fallback.or_else(|| {
                let source = sources.len();
                sources.push(source_for(
                    slot,
                    raw_defaults[slot],
                    slot != 0 && rules[slot] & 1 == 0,
                ));
                Some(source)
            });
        }
    }

    let mut compact = vec![-1; sources.len()];
    let mut used = 0;
    let mut leaf_of = |slot: usize| {
        let source = slot_sources[slot].expect("resolved palette slot");
        let leaf = sources[source].leaf;
        if compact[source] < 0 && sources[source].dependent {
            compact[source] = used as i32;
            leaves[used] = leaf;
            used += 1;
        }
        slots[slot].raw = leaf.raw;
        slots[slot].leaf = compact[source];
        compact[source]
    };
    let mut contrast_keys = vec![false; count];
    for pair in contrast {
        let over = leaf_of(pair.over as usize);
        let under = leaf_of(pair.under as usize);
        contrast_keys[pair.over as usize] |= over >= 0 || under >= 0;
    }
    let keys: Vec<_> = (0..count)
        .map(|slot| leaf_of(slot) >= 0 && !contrast_keys[slot])
        .collect();
    for (slot, key) in slots.iter_mut().zip(keys) {
        slot.write_key = u8::from(key);
    }
    used
}

#[no_mangle]
pub unsafe extern "C" fn td_theme_accent_encode(
    entries: *const Entry,
    count: usize,
    output: *mut u8,
) -> usize {
    if count == 0 {
        return 0;
    }
    let entries = unsafe { slice::from_raw_parts(entries, count) };
    let size = 4 + count * 8;
    let output = unsafe { slice::from_raw_parts_mut(output, size) };
    output[..4].copy_from_slice(&(count as i32).to_be_bytes());
    for (record, entry) in output[4..].chunks_exact_mut(8).zip(entries) {
        record[..4].copy_from_slice(&entry.kind.to_be_bytes());
        record[4..].copy_from_slice(&entry.raw.to_be_bytes());
    }
    size
}

#[no_mangle]
pub unsafe extern "C" fn td_theme_accent_decode(
    data: *const u8,
    size: usize,
    output: *mut Entry,
) -> i32 {
    if size == 0 {
        return 0;
    }
    let data = unsafe { slice::from_raw_parts(data, size) };
    let Some(count) = data
        .first_chunk::<4>()
        .map(|bytes| i32::from_be_bytes(*bytes))
    else {
        return -1;
    };
    if !(1..=4).contains(&count) || size < 4 + count as usize * 8 {
        return -1;
    }
    let mut entries = [None; 4];
    for record in data[4..].chunks_exact(8).take(count as usize) {
        let kind = i32::from_be_bytes(record[..4].try_into().unwrap());
        let Some(slot) = entries.get_mut(kind as usize) else {
            return -1;
        };
        let raw = u32::from_be_bytes(record[4..].try_into().unwrap());
        slot.get_or_insert(Entry { kind, raw });
    }
    let mut written = 0;
    for entry in entries.into_iter().flatten() {
        unsafe { output.add(written).write(entry) };
        written += 1;
    }
    written as i32
}

#[no_mangle]
pub extern "C" fn td_theme_accent_lightness(lightness: i32, min: i32, max: i32) -> i32 {
    lightness.clamp(min, max)
}

#[no_mangle]
pub extern "C-unwind" fn td_theme_accent_select(
    enabled: bool,
    context: *mut std::ffi::c_void,
    read: extern "C-unwind" fn(*mut std::ffi::c_void, bool) -> bool,
) {
    if !enabled || !read(context, true) {
        read(context, false);
    }
}

const IGNORED: &[&[u8]] = &[
    b"boxTextFgGood",
    b"boxTextFgError",
    b"callIconFg",
    b"historyPeer1NameFg",
    b"historyPeer1NameFgSelected",
    b"historyPeer1UserpicBg",
    b"historyPeer2NameFg",
    b"historyPeer2NameFgSelected",
    b"historyPeer2UserpicBg",
    b"historyPeer3NameFg",
    b"historyPeer3NameFgSelected",
    b"historyPeer3UserpicBg",
    b"historyPeer4NameFg",
    b"historyPeer4NameFgSelected",
    b"historyPeer4UserpicBg",
    b"historyPeer5NameFg",
    b"historyPeer5NameFgSelected",
    b"historyPeer5UserpicBg",
    b"historyPeer6NameFg",
    b"historyPeer6NameFgSelected",
    b"historyPeer6UserpicBg",
    b"historyPeer7NameFg",
    b"historyPeer7NameFgSelected",
    b"historyPeer7UserpicBg",
    b"historyPeer8NameFg",
    b"historyPeer8NameFgSelected",
    b"historyPeer8UserpicBg",
    b"historyPeer1UserpicBg2",
    b"historyPeer2UserpicBg2",
    b"historyPeer3UserpicBg2",
    b"historyPeer4UserpicBg2",
    b"historyPeer5UserpicBg2",
    b"historyPeer6UserpicBg2",
    b"historyPeer7UserpicBg2",
    b"historyPeer8UserpicBg2",
    b"msgFile1Bg",
    b"msgFile1BgDark",
    b"msgFile1BgOver",
    b"msgFile1BgSelected",
    b"msgFile2Bg",
    b"msgFile2BgDark",
    b"msgFile2BgOver",
    b"msgFile2BgSelected",
    b"msgFile3Bg",
    b"msgFile3BgDark",
    b"msgFile3BgOver",
    b"msgFile3BgSelected",
    b"msgFile4Bg",
    b"msgFile4BgDark",
    b"msgFile4BgOver",
    b"msgFile4BgSelected",
    b"mediaviewFileRedCornerFg",
    b"mediaviewFileYellowCornerFg",
    b"mediaviewFileGreenCornerFg",
    b"mediaviewFileBlueCornerFg",
    b"settingsIconBg1",
    b"settingsIconBg2",
    b"settingsIconBg3",
    b"settingsIconBg4",
    b"settingsIconBg5",
    b"settingsIconBg6",
    b"settingsIconBg8",
    b"settingsIconBgArchive",
    b"premiumButtonBg1",
    b"premiumButtonBg2",
    b"premiumButtonBg3",
    b"premiumIconBg1",
    b"premiumIconBg2",
];

const NIGHT: &[ContrastRule] = &[
    (b"activeButtonFg", b"2f6ea5", b"17212b"),
    (b"profileVerifiedCheckFg", b"5288c1", b"17212b"),
    (b"overviewCheckFgActive", b"5288c1", b"17212b"),
    (b"historyFileInIconFg", b"3f96d0", b"182533"),
    (b"historyFileInIconFgSelected", b"6ab4f4", b"2e70a5"),
    (b"historyFileInRadialFg", b"3f96d0", b"182533"),
    (b"historyFileInRadialFgSelected", b"6ab4f4", b"2e70a5"),
    (b"historyFileOutIconFg", b"4c9ce2", b"2b5278"),
    (b"historyFileOutIconFgSelected", b"58abf3", b"2e70a5"),
    (b"historyFileOutRadialFg", b"4c9ce2", b"2b5278"),
    (b"historyFileOutRadialFgSelected", b"58abf3", b"2e70a5"),
];

const NIGHT_GREEN: &[ContrastRule] = &[
    (b"activeButtonFg", b"2da192", b"282e33"),
    (b"profileVerifiedCheckFg", b"3fc1b0", b"282e33"),
    (b"overviewCheckFgActive", b"3fc1b0", b"282e33"),
];

type ContrastRule = (&'static [u8], &'static [u8], &'static [u8]);

impl From<&'static [u8]> for Bytes {
    fn from(bytes: &'static [u8]) -> Self {
        Self {
            data: bytes.as_ptr(),
            size: bytes.len(),
        }
    }
}

#[repr(C)]
pub struct Bounds {
    min: i32,
    max: i32,
    threshold: i32,
}

#[no_mangle]
pub unsafe extern "C-unwind" fn td_theme_accent_configure(
    kind: i32,
    bounds: *mut Bounds,
    context: *mut std::ffi::c_void,
    rule: extern "C-unwind" fn(*mut std::ffi::c_void, Bytes, Bytes, Bytes),
) {
    let (min, max, contrast): (_, _, &[ContrastRule]) = match kind {
        0 | 1 => (0, 160, &[]),
        2 => (64, 255, NIGHT),
        3 => (64, 255, NIGHT_GREEN),
        _ => (0, 255, &[]),
    };
    unsafe {
        bounds.write(Bounds {
            min,
            max,
            threshold: 15,
        })
    };
    for &key in IGNORED {
        rule(context, key.into(), (&[][..]).into(), (&[][..]).into());
    }
    for &(key, over, under) in contrast {
        rule(context, key.into(), over.into(), under.into());
    }
}
