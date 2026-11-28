use std::ffi::c_void;

const CHANGE_VIEWER_LIMIT: i32 = 2;

type PositionAt = extern "C" fn(*const c_void, i32) -> i64;

#[repr(C)]
pub struct OptionalCount {
    value: i32,
    known: bool,
}

impl OptionalCount {
    fn get(self) -> Option<i32> {
        self.known.then_some(self.value)
    }
}

#[repr(C)]
pub struct Selection {
    offset: i32,
    index: i32,
    count: i32,
    update: bool,
    refresh_viewer: bool,
}

fn partition_point(size: i32, mut precedes: impl FnMut(i32) -> bool) -> i32 {
    let mut first = 0;
    let mut last = size;
    while first < last {
        let middle = first + (last - first) / 2;
        if precedes(middle) {
            first = middle + 1;
        } else {
            last = middle;
        }
    }
    first
}

#[no_mangle]
pub extern "C" fn tdesktop_pinned_tracker_next(
    context: *const c_void,
    position_at: PositionAt,
    size: i32,
    around: i64,
) -> i32 {
    partition_point(size, |offset| position_at(context, offset) <= around)
}

#[no_mangle]
pub extern "C" fn tdesktop_pinned_tracker_select(
    context: *const c_void,
    position_at: PositionAt,
    size: i32,
    around: i64,
    full_count: OptionalCount,
    skipped_before: OptionalCount,
    skipped_after: OptionalCount,
) -> Selection {
    let before = partition_point(size, |offset| position_at(context, offset) < around);
    let after = size - before;
    let skipped_before = skipped_before.get();
    let skipped_after = skipped_after.get();
    let update =
        (before > 0 || skipped_before == Some(0)) && (after > 0 || skipped_after == Some(0));
    let refresh_viewer = !update
        || (before <= CHANGE_VIEWER_LIMIT && skipped_before != Some(0))
        || (after <= CHANGE_VIEWER_LIMIT && skipped_after != Some(0));

    let mut selection = Selection {
        offset: -1,
        index: 0,
        count: 0,
        update,
        refresh_viewer,
    };
    if update && size > 0 {
        selection.count = full_count.get().unwrap_or(1).max(size);
        if before > 0 {
            selection.offset = before - 1;
            let index = if let Some(skipped) = skipped_before {
                skipped + before
            } else if let Some(skipped) = skipped_after {
                selection.count - skipped - after
            } else {
                1
            };
            selection.index = index - 1;
        } else {
            selection.offset = 0;
        }
    }
    selection
}
