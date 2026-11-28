// Telegram Desktop. See LEGAL for license and copyright information.

/// Extend the loaded edges in response order. Overlapping rows never fill
/// holes inside the loaded window, and the front batch keeps its server order.
///
/// # Safety
/// List must be writable for length + page_length initialized i64 entries.
/// Page must be readable for page_length entries and disjoint from the list.
/// Zero-length arrays may be null.
#[no_mangle]
pub unsafe extern "C" fn tg_saved_sublist_merge_page(
    list: *mut i64,
    length: usize,
    page: *const i64,
    page_length: usize,
    to_front: u8,
) -> usize {
    if page_length == 0 {
        return length;
    }
    let list = unsafe { std::slice::from_raw_parts_mut(list, length + page_length) };
    let page = unsafe { std::slice::from_raw_parts(page, page_length) };
    let front = list[..length].first().copied().filter(|_| to_front != 0);
    let mut back = list[..length].last().copied();
    let mut size = length;
    if let Some(front) = front {
        for &id in page.iter().filter(|&&id| id > front) {
            list[size] = id;
            size += 1;
        }
        list[..size].rotate_right(size - length);
    }
    for &id in page {
        if front.is_some_and(|front| id > front) {
            continue;
        }
        if back.map_or(true, |back| id < back) {
            list[size] = id;
            size += 1;
            back = Some(id);
        }
    }
    size
}

#[repr(C)]
#[derive(PartialEq, Eq, PartialOrd, Ord)]
pub struct SavedSublistFullId {
    peer: u64,
    msg: i64,
}

/// # Safety
/// IDs must be writable for length entries and match SavedSublistFullId layout.
#[no_mangle]
pub unsafe extern "C" fn tg_saved_sublist_sort_local(ids: *mut SavedSublistFullId, length: usize) {
    if length > 1 {
        unsafe { std::slice::from_raw_parts_mut(ids, length) }.sort_unstable();
    }
}
