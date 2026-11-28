// This file is part of Telegram Desktop.
// See the LEGAL file for licensing information.

use std::collections::{BTreeMap, HashSet};
use std::ffi::c_void;
use std::slice;
use std::sync::Arc;

#[repr(C)]
#[derive(Clone, Copy)]
pub struct Text {
    data: *const u16,
    size: usize,
}

impl Text {
    fn view(text: Option<&[u16]>) -> Self {
        text.map_or(
            Self {
                data: std::ptr::null(),
                size: 0,
            },
            |units| Self {
                data: units.as_ptr(),
                size: units.len(),
            },
        )
    }

    unsafe fn copy(self) -> Option<Vec<u16>> {
        (!self.data.is_null()).then(|| unsafe { borrowed(self.data, self.size) }.to_vec())
    }
}

#[repr(C)]
pub struct Entry {
    emoji: usize,
    text: Text,
}

#[repr(C)]
pub struct Change {
    key: Text,
    entries: *const Entry,
    count: usize,
    remove: u8,
}

#[repr(C)]
pub struct Locale {
    dictionary: *const Dictionary,
    skip: u8,
}

#[repr(C)]
#[derive(Clone, Copy)]
pub struct Match {
    emoji: usize,
    label: Text,
    replacement: Text,
}

#[derive(Clone)]
struct Item {
    emoji: usize,
    text: Option<Vec<u16>>,
}

#[derive(Clone)]
struct Keyword {
    null_key: bool,
    items: Vec<Item>,
}

#[derive(Clone, Default)]
pub struct Dictionary {
    version: i32,
    max_length: usize,
    keywords: Arc<BTreeMap<Vec<u16>, Keyword>>,
}

unsafe fn borrowed<'a, T>(data: *const T, size: usize) -> &'a [T] {
    if size == 0 {
        &[]
    } else {
        unsafe { slice::from_raw_parts(data, size) }
    }
}

#[no_mangle]
pub extern "C" fn td_emoji_keywords_new() -> *mut Dictionary {
    Box::into_raw(Box::default())
}

#[no_mangle]
pub unsafe extern "C" fn td_emoji_keywords_clone(dictionary: &Dictionary) -> *mut Dictionary {
    Box::into_raw(Box::new(dictionary.clone()))
}

#[no_mangle]
pub unsafe extern "C" fn td_emoji_keywords_free(dictionary: *mut Dictionary) {
    if !dictionary.is_null() {
        drop(unsafe { Box::from_raw(dictionary) });
    }
}

#[no_mangle]
pub unsafe extern "C" fn td_emoji_keywords_version(dictionary: &Dictionary) -> i32 {
    dictionary.version
}

#[no_mangle]
pub unsafe extern "C" fn td_emoji_keywords_reset_version(dictionary: &mut Dictionary) {
    dictionary.version = 0;
}

#[no_mangle]
pub unsafe extern "C" fn td_emoji_keywords_max_length(dictionary: &Dictionary) -> usize {
    dictionary.max_length
}

#[no_mangle]
pub unsafe extern "C" fn td_emoji_keywords_apply(
    dictionary: &mut Dictionary,
    version: i32,
    changes: *const Change,
    count: usize,
) {
    dictionary.version = version;
    if count == 0 {
        return;
    }
    let keywords = Arc::make_mut(&mut dictionary.keywords);
    for change in unsafe { borrowed(changes, count) } {
        let key = unsafe { borrowed(change.key.data, change.key.size) };
        let entries = unsafe { borrowed(change.entries, change.count) };
        if change.remove != 0 {
            if let Some(keyword) = keywords.get_mut(key) {
                let deleted: HashSet<&[u16]> = entries
                    .iter()
                    .map(|entry| unsafe { borrowed(entry.text.data, entry.text.size) })
                    .collect();
                keyword
                    .items
                    .retain(|item| !deleted.contains(item.text.as_deref().unwrap_or_default()));
                if keyword.items.is_empty() {
                    keywords.remove(key);
                }
            }
        } else {
            let keyword = keywords.entry(key.to_vec()).or_insert_with(|| Keyword {
                null_key: change.key.data.is_null(),
                items: Vec::new(),
            });
            keyword.items.extend(
                entries
                    .iter()
                    .filter(|entry| entry.emoji != 0)
                    .map(|entry| Item {
                        emoji: entry.emoji,
                        text: unsafe { entry.text.copy() },
                    }),
            );
        }
    }
    dictionary.max_length = keywords.keys().map(Vec::len).max().unwrap_or(0);
}

#[no_mangle]
pub unsafe extern "C" fn td_emoji_keywords_snapshot(
    dictionary: &Dictionary,
    context: *const c_void,
    sink: unsafe extern "C" fn(*const c_void, i32, *const Change, usize),
) {
    let entries: Vec<_> = dictionary
        .keywords
        .values()
        .flat_map(|keyword| {
            keyword.items.iter().map(|item| Entry {
                emoji: item.emoji,
                text: Text::view(item.text.as_deref()),
            })
        })
        .collect();
    let mut offset = 0;
    let changes: Vec<_> = dictionary
        .keywords
        .iter()
        .map(|(key, keyword)| {
            let count = keyword.items.len();
            let items = &entries[offset..offset + count];
            offset += count;
            Change {
                key: Text::view((!keyword.null_key).then_some(key.as_slice())),
                entries: items.as_ptr(),
                count,
                remove: 0,
            }
        })
        .collect();
    unsafe { sink(context, dictionary.version, changes.as_ptr(), changes.len()) };
}

#[no_mangle]
pub unsafe extern "C" fn td_emoji_keywords_query(
    locales: *const Locale,
    locale_count: usize,
    query: Text,
    exact: u8,
    suggestions: *const Match,
    suggestion_count: usize,
    context: *mut c_void,
    sink: unsafe extern "C" fn(*mut c_void, *const Match, usize),
) {
    let query = unsafe { borrowed(query.data, query.size) };
    if query.is_empty() {
        return;
    }
    let mut result = Vec::new();
    let mut previous_locales = HashSet::new();
    for locale in unsafe { borrowed(locales, locale_count) } {
        let dictionary = unsafe { &*locale.dictionary };
        if locale.skip != 0 || query.len() > dictionary.max_length {
            continue;
        }
        let mut previous_keys = HashSet::new();
        let first = result.len();
        for (key, keyword) in dictionary
            .keywords
            .range::<[u16], _>((std::ops::Bound::Included(query), std::ops::Bound::Unbounded))
        {
            if (exact != 0 && key.as_slice() != query) || !key.starts_with(query) {
                break;
            }
            let label = Text::view((!keyword.null_key).then_some(key.as_slice()));
            // Each key is a batch. Repeated emoji within a single key survive.
            result.extend(
                keyword
                    .items
                    .iter()
                    .filter(|item| {
                        !previous_keys.contains(&item.emoji)
                            && !previous_locales.contains(&item.emoji)
                    })
                    .map(|item| Match {
                        emoji: item.emoji,
                        label,
                        replacement: Text::view(item.text.as_deref()),
                    }),
            );
            previous_keys.extend(keyword.items.iter().map(|item| item.emoji));
        }
        previous_locales.extend(result[first..].iter().map(|item| item.emoji));
    }
    if exact == 0 {
        result.extend(
            unsafe { borrowed(suggestions, suggestion_count) }
                .iter()
                .copied()
                .filter(|item| item.emoji != 0 && !previous_locales.contains(&item.emoji)),
        );
    }
    unsafe { sink(context, result.as_ptr(), result.len()) };
}

#[no_mangle]
pub unsafe extern "C" fn td_emoji_keywords_rank(
    matches: *const usize,
    match_count: usize,
    recent: *const usize,
    recent_count: usize,
    order: *mut usize,
) {
    if match_count == 0 {
        return;
    }
    let matches = unsafe { borrowed(matches, match_count) };
    let recent = unsafe { borrowed(recent, recent_count) };
    for index in 0..match_count {
        unsafe { order.add(index).write(index) };
    }
    let order = unsafe { slice::from_raw_parts_mut(order, match_count) };
    let mut boundary = 0;
    for emoji in recent {
        if let Some(index) = order.iter().position(|&index| matches[index] == *emoji) {
            // The pinned code advances the boundary only for actual rotations.
            if index > boundary {
                order[boundary..=index].rotate_right(1);
                boundary += 1;
            }
        }
    }
}
