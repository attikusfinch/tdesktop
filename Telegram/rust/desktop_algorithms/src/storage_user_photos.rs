/* Telegram Desktop Rust migration, GPL-3.0-or-later.
 * storage/storage_user_photos.cpp at e8b22f48c1ba4900473b6982842e97a05c58ce2b.
 * Original notices: https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL */
use self::model::*;
use std::{
    collections::VecDeque,
    mem::{align_of, size_of},
    ptr, slice,
};
pub struct TgUserPhotos {
    state: UserPhotos,
    frames: usize,
}
pub struct TgUserPhotosFrame {
    owner: usize,
    user: u64,
    frame: Frame,
}
pub struct TgUserPhotosResult(QueryResult);
#[repr(C)]
#[derive(Clone, Copy)]
pub struct TgUserPhotosOp {
    pub ids: *const u64,
    pub length: usize,
    pub first: u64,
    pub second: u64,
    pub count: i32,
    pub kind: u8,
    pub reserved: [u8; 3],
}
#[repr(C)]
#[derive(Clone, Copy, Debug, Default, PartialEq, Eq)]
pub struct TgUserPhotosInfo {
    pub back: u64,
    pub length: usize,
    pub count: i32,
    pub known: u8,
    pub reserved: [u8; 3],
}
#[repr(C)]
#[derive(Clone, Copy, Debug, Default, PartialEq, Eq)]
pub struct TgUserPhotosEvent {
    pub user: u64,
    pub count: i32,
    pub kind: u8,
    pub known: u8,
    pub reserved: [u8; 2],
}
#[repr(C)]
#[derive(Clone, Copy, Debug, Default)]
pub struct TgUserPhotosQuery {
    pub photo: u64,
    pub before: i32,
    pub after: i32,
    pub back: u8,
    pub reserved: [u8; 7],
}
#[repr(C)]
#[derive(Clone, Copy, Debug, Default, PartialEq, Eq)]
pub struct TgUserPhotosResultInfo {
    pub length: usize,
    pub count: i32,
    pub skipped_before: i32,
    pub skipped_after: i32,
    pub flags: u8,
    pub reserved: [u8; 3],
}
fn span<T>(p: *const T, n: usize, empty: bool) -> Option<(usize, usize)> {
    if p.is_null() {
        return (empty && n == 0).then_some((0, 0));
    }
    let start = p as usize;
    if start % align_of::<T>() != 0 {
        return None;
    }
    let bytes = n.checked_mul(size_of::<T>())?;
    if bytes > isize::MAX as usize {
        return None;
    }
    Some((start, start.checked_add(bytes)?))
}
fn separate(a: (usize, usize), b: (usize, usize)) -> bool {
    a.0 == a.1 || b.0 == b.1 || a.1 <= b.0 || b.1 <= a.0
}
fn pair<T, U>(a: *const T, b: *const U) -> bool {
    match (span(a, 1, false), span(b, 1, false)) {
        (Some(a), Some(b)) => separate(a, b),
        _ => false,
    }
}
fn copy_shape<T>(handle: *const T, out: *mut u64, cap: usize, written: *mut usize) -> bool {
    match (
        span(handle, 1, false),
        span(out, cap, true),
        span(written, 1, false),
    ) {
        (Some(h), Some(o), Some(w)) => separate(h, o) && separate(h, w) && separate(o, w),
        _ => false,
    }
}
unsafe fn copy(ids: &VecDeque<u64>, out: *mut u64, cap: usize, written: *mut usize) -> u8 {
    if cap < ids.len() {
        return 3;
    }
    for (i, id) in ids.iter().enumerate() {
        // SAFETY: caller checked disjoint geometry and guarantees capacity/live writable output.
        unsafe {
            out.add(i).write(*id);
        }
    }
    // SAFETY: caller checked disjoint written shape and guarantees exclusive writable storage.
    unsafe {
        written.write(ids.len());
    }
    0
}
#[no_mangle]
pub extern "C" fn tg_user_photos_new() -> *mut TgUserPhotos {
    guarded(|| {
        Box::into_raw(Box::new(TgUserPhotos {
            state: UserPhotos::default(),
            frames: 0,
        }))
    })
}
/// Releases an owner; active frames abort to prevent an invalid retained owner.
/// # Safety
/// Non-null handle is a live unique constructor allocation, no concurrent access.
#[no_mangle]
pub unsafe extern "C" fn tg_user_photos_free(p: *mut TgUserPhotos) {
    guarded(|| {
        if p.is_null() {
            return;
        }
        // SAFETY: caller guarantees unique live constructor handle.
        let owner = unsafe { Box::from_raw(p) };
        if owner.frames != 0 {
            std::process::abort();
        }
        drop(owner);
    })
}
/// Queries directory presence.
/// # Safety
/// Handle is live, shared-readable and synchronized with mutation/free.
#[no_mangle]
pub unsafe extern "C" fn tg_user_photos_contains(p: *const TgUserPhotos, user: u64) -> u8 {
    guarded(|| {
        if span(p, 1, false).is_none() {
            return 255;
        }
        // SAFETY: shape checked; caller guarantees live shared owner.
        u8::from(unsafe { (&*p).state.contains(user) })
    })
}
/// Enforces the authoritative per-user index.
/// # Safety
/// Live exclusive owner/output are aligned and disjoint; output writable.
#[no_mangle]
pub unsafe extern "C" fn tg_user_photos_enforce(
    p: *mut TgUserPhotos,
    user: u64,
    out: *mut u8,
) -> u8 {
    guarded(|| {
        if !pair(p, out) {
            return 255;
        }
        // SAFETY: checked disjoint geometry; caller guarantees exclusive live owner/output.
        unsafe {
            let result = (&mut *p).state.enforce(user);
            out.write(u8::from(result));
        }
        0
    })
}
/// Reads current list metadata without capturing the borrowed view.
/// # Safety
/// Live synchronized owner and exclusively writable output are aligned/disjoint.
#[no_mangle]
pub unsafe extern "C" fn tg_user_photos_info(
    p: *const TgUserPhotos,
    user: u64,
    out: *mut TgUserPhotosInfo,
) -> u8 {
    guarded(|| {
        if !pair(p, out) {
            return 255;
        }
        // SAFETY: geometry checked; caller guarantees shared live owner.
        let Some(list) = (unsafe { (&*p).state.list(user) }) else {
            return 1;
        };
        let result = TgUserPhotosInfo {
            back: list.back,
            length: list.ids.len(),
            count: list.count.unwrap_or(0),
            known: u8::from(list.count.is_some()),
            reserved: [0; 3],
        };
        // SAFETY: checked output shape/disjointness with caller-guaranteed writable allocation.
        unsafe {
            out.write(result);
        }
        0
    })
}
/// Copies the current live per-user view, without advancing any frame.
/// # Safety
/// Owner, full capacity output and written ranges satisfy the header's disjoint/live contract.
#[no_mangle]
pub unsafe extern "C" fn tg_user_photos_copy_ids(
    p: *const TgUserPhotos,
    user: u64,
    out: *mut u64,
    cap: usize,
    written: *mut usize,
) -> u8 {
    guarded(|| {
        if !copy_shape(p, out, cap, written) {
            return 255;
        }
        // SAFETY: caller guarantees live shared owner, geometry excludes output alias.
        let Some(list) = (unsafe { (&*p).state.list(user) }) else {
            return 1;
        };
        // SAFETY: output/written geometry checked; caller guarantees initialized writable ranges.
        unsafe { copy(&list.ids, out, cap, written) }
    })
}
/// Creates a callback-free operation frame bound to one owner allocation.
/// # Safety
/// Owner exclusive/live; input/selected array initialized aligned live and pairwise disjoint.
#[no_mangle]
pub unsafe extern "C" fn tg_user_photos_frame_new(
    p: *mut TgUserPhotos,
    user: u64,
    input: *const TgUserPhotosOp,
) -> *mut TgUserPhotosFrame {
    guarded(|| {
        if !pair(p, input) {
            return ptr::null_mut();
        }
        // SAFETY: shape/disjointness checked; caller guarantees initialized live command.
        let i = unsafe { input.read() };
        if i.kind > 5 || i.reserved != [0; 3] {
            return ptr::null_mut();
        }
        let operation = match i.kind {
            0 => Operation::SetBack(i.first),
            1 => Operation::AddNew(i.first),
            2 => {
                let Some(a) = span(i.ids, i.length, true) else {
                    return ptr::null_mut();
                };
                if !separate(a, span(p, 1, false).unwrap())
                    || !separate(a, span(input, 1, false).unwrap())
                {
                    return ptr::null_mut();
                }
                let ids = if i.length == 0 {
                    Vec::new()
                } else {
                    // SAFETY: selected array geometry/disjointness checked; caller guarantees live initialized elements.
                    unsafe { slice::from_raw_parts(i.ids, i.length) }.to_vec()
                };
                Operation::AddSlice(ids, i.count)
            }
            3 => Operation::RemoveOne(i.first),
            4 => Operation::RemoveAfter(i.first),
            5 => Operation::Replace(i.first, i.second),
            _ => unreachable!(),
        };
        // SAFETY: owner is live/exclusive and disjoint from input by caller contract.
        let owner = unsafe { &mut *p };
        let Some(count) = owner.frames.checked_add(1) else {
            return ptr::null_mut();
        };
        let result = Box::into_raw(Box::new(TgUserPhotosFrame {
            owner: p as usize,
            user,
            frame: Frame::new(operation),
        }));
        owner.frames = count;
        result
    })
}
/// Advances one stage. Native dispatch occurs only after this function returns.
/// # Safety
/// Live exclusive owner/frame and writable event are aligned, pairwise disjoint.
#[no_mangle]
pub unsafe extern "C" fn tg_user_photos_frame_next(
    p: *mut TgUserPhotos,
    f: *mut TgUserPhotosFrame,
    out: *mut TgUserPhotosEvent,
) -> u8 {
    guarded(|| {
        if !pair(p, f) || !pair(p, out) || !pair(f, out) {
            return 255;
        }
        // SAFETY: checked shapes/disjointness; caller guarantees exclusive live allocations.
        let (owner, frame) = unsafe { (&mut *p, &mut *f) };
        if frame.owner != p as usize {
            return 255;
        }
        let Ok(event) = owner.state.advance(frame.user, &mut frame.frame) else {
            return 2;
        };
        let result = if let Some(e) = event {
            TgUserPhotosEvent {
                user: frame.user,
                count: e.count.unwrap_or(0),
                known: u8::from(e.count.is_some()),
                kind: 1,
                reserved: [0; 2],
            }
        } else {
            TgUserPhotosEvent::default()
        };
        // SAFETY: checked output shape/disjointness; caller guarantees exclusive writable storage.
        unsafe {
            out.write(result);
        }
        0
    })
}
/// Releases a frame, executing no native events.
/// # Safety
/// Frame is live/unique and its bound owner remains live and exclusively accessible.
#[no_mangle]
pub unsafe extern "C" fn tg_user_photos_frame_free(p: *mut TgUserPhotosFrame) {
    guarded(|| {
        if p.is_null() {
            return;
        }
        // SAFETY: caller transfers this constructor allocation once with bound owner still live.
        let frame = unsafe { Box::from_raw(p) };
        // SAFETY: header requires bound owner to outlive every frame, with exclusive access for this call.
        let owner = unsafe { &mut *(frame.owner as *mut TgUserPhotos) };
        owner.frames = owner
            .frames
            .checked_sub(1)
            .unwrap_or_else(|| std::process::abort());
        drop(frame);
    })
}
/// Captures an independent query result at subscription time.
/// # Safety
/// Owner shared/live and query initialized/aligned/disjoint; no concurrent mutation.
#[no_mangle]
pub unsafe extern "C" fn tg_user_photos_query_new(
    p: *const TgUserPhotos,
    user: u64,
    input: *const TgUserPhotosQuery,
) -> *mut TgUserPhotosResult {
    guarded(|| {
        if !pair(p, input) {
            return ptr::null_mut();
        }
        // SAFETY: checked geometry; caller guarantees initialized live query and shared owner.
        let (owner, i) = unsafe { (&*p, input.read()) };
        if i.reserved != [0; 7] {
            return ptr::null_mut();
        }
        let Ok(result) = owner
            .state
            .query(user, i.photo, i.back != 0, i.before, i.after)
        else {
            return ptr::null_mut();
        };
        Box::into_raw(Box::new(TgUserPhotosResult(result)))
    })
}
/// Reads a captured query's initialized metadata.
/// # Safety
/// Result shared/live and output exclusively writable are aligned and disjoint.
#[no_mangle]
pub unsafe extern "C" fn tg_user_photos_result_info(
    p: *const TgUserPhotosResult,
    out: *mut TgUserPhotosResultInfo,
) -> u8 {
    guarded(|| {
        if !pair(p, out) {
            return 255;
        }
        // SAFETY: checked shapes/disjointness; caller guarantees live shared result.
        let r = unsafe { &(*p).0 };
        let result = TgUserPhotosResultInfo {
            length: r.ids.len(),
            count: r.count.unwrap_or(0),
            skipped_before: r.skipped_before.unwrap_or(0),
            skipped_after: r.skipped_after,
            flags: u8::from(r.emits)
                | (u8::from(r.count.is_some()) << 1)
                | (u8::from(r.skipped_before.is_some()) << 2),
            reserved: [0; 3],
        };
        // SAFETY: checked disjoint output with caller-guaranteed exclusive writable allocation.
        unsafe {
            out.write(result);
        }
        0
    })
}
/// Copies a captured query's owned IDs.
/// # Safety
/// Live result/full capacity output/written ranges satisfy the header contract.
#[no_mangle]
pub unsafe extern "C" fn tg_user_photos_result_copy(
    p: *const TgUserPhotosResult,
    out: *mut u64,
    cap: usize,
    written: *mut usize,
) -> u8 {
    guarded(|| {
        if !copy_shape(p, out, cap, written) {
            return 255;
        }
        // SAFETY: checked geometry with live shared result and disjoint caller-writable outputs.
        unsafe { copy(&(*p).0.ids, out, cap, written) }
    })
}
/// Releases an independent query result; NULL is a no-op.
/// # Safety
/// Non-null result is its unique live constructor allocation.
#[no_mangle]
pub unsafe extern "C" fn tg_user_photos_result_free(p: *mut TgUserPhotosResult) {
    guarded(|| {
        if !p.is_null() {
            // SAFETY: caller transfers the unique live result allocation exactly once.
            unsafe {
                drop(Box::from_raw(p));
            }
        }
    })
}

fn guarded<T>(f: impl FnOnce() -> T) -> T {
    match std::panic::catch_unwind(std::panic::AssertUnwindSafe(f)) {
        Ok(value) => value,
        Err(_) => std::process::abort(),
    }
}

mod model {
    use std::collections::{BTreeMap, VecDeque};

    #[derive(Clone, Debug, Default, PartialEq, Eq)]
    pub struct List {
        pub ids: VecDeque<u64>,
        pub count: Option<i32>,
        pub back: u64,
    }
    #[derive(Clone, Debug, Default, PartialEq, Eq)]
    pub struct UserPhotos {
        lists: BTreeMap<u64, List>,
    }
    #[derive(Clone, Debug, PartialEq, Eq)]
    pub enum Operation {
        SetBack(u64),
        AddNew(u64),
        AddSlice(Vec<u64>, i32),
        RemoveOne(u64),
        RemoveAfter(u64),
        Replace(u64, u64),
    }
    #[derive(Clone, Copy, Debug, PartialEq, Eq)]
    enum Stage {
        Begin,
        AfterDetach,
        Complete,
    }
    #[derive(Clone, Debug)]
    pub struct Frame {
        operation: Operation,
        stage: Stage,
    }
    #[derive(Clone, Copy, Debug, PartialEq, Eq)]
    pub struct Event {
        pub count: Option<i32>,
    }
    #[derive(Clone, Copy, Debug, PartialEq, Eq)]
    pub struct DomainError;
    #[derive(Clone, Debug, Default, PartialEq, Eq)]
    pub struct QueryResult {
        pub emits: bool,
        pub count: Option<i32>,
        pub skipped_before: Option<i32>,
        pub skipped_after: i32,
        pub ids: VecDeque<u64>,
    }

    fn delta(value: Option<i32>, amount: i32) -> Result<Option<i32>, DomainError> {
        value
            .map(|v| v.checked_add(amount).ok_or(DomainError))
            .transpose()
    }
    fn attach(list: &mut List) -> Result<(), DomainError> {
        if list.back != 0 {
            let count = delta(list.count, 1)?;
            list.ids.push_front(list.back);
            list.count = count;
        }
        Ok(())
    }
    fn remove_one(list: &mut List, id: u64) -> Result<(), DomainError> {
        if let Some(at) = list.ids.iter().position(|&v| v == id) {
            let count = delta(list.count, -1)?;
            list.ids.remove(at);
            list.count = count;
        } else {
            list.count = None;
        }
        Ok(())
    }
    impl UserPhotos {
        pub fn contains(&self, user: u64) -> bool {
            self.lists.contains_key(&user)
        }
        pub fn enforce(&mut self, user: u64) -> bool {
            match self.lists.entry(user) {
                std::collections::btree_map::Entry::Vacant(e) => {
                    e.insert(List::default());
                    true
                }
                std::collections::btree_map::Entry::Occupied(_) => false,
            }
        }
        pub fn list(&self, user: u64) -> Option<&List> {
            self.lists.get(&user)
        }
        pub fn advance(
            &mut self,
            user: u64,
            frame: &mut Frame,
        ) -> Result<Option<Event>, DomainError> {
            if frame.stage == Stage::Complete {
                return Ok(None);
            }
            let creates = matches!(
                frame.operation,
                Operation::SetBack(_) | Operation::AddNew(_) | Operation::AddSlice(..)
            );
            if !self.contains(user) {
                if creates {
                    self.enforce(user);
                } else {
                    frame.stage = Stage::Complete;
                    return Ok(None);
                }
            }
            let list = self.lists.get_mut(&user).expect("enforced list");
            if frame.stage == Stage::Begin {
                match &frame.operation {
                    Operation::SetBack(id) if list.back == *id => {
                        frame.stage = Stage::Complete;
                        return Ok(None);
                    }
                    Operation::AddNew(id) if list.ids.contains(id) => {
                        frame.stage = Stage::Complete;
                        return Ok(None);
                    }
                    Operation::SetBack(_) | Operation::AddNew(_) | Operation::AddSlice(..) => {
                        if list.back != 0 {
                            remove_one(list, list.back)?;
                            frame.stage = Stage::AfterDetach;
                            return Ok(Some(Event { count: list.count }));
                        }
                        frame.stage = Stage::AfterDetach;
                    }
                    Operation::RemoveOne(id) => {
                        remove_one(list, *id)?;
                        frame.stage = Stage::Complete;
                        return Ok(Some(Event { count: list.count }));
                    }
                    Operation::RemoveAfter(id) => {
                        if let Some(at) = list.ids.iter().position(|&v| v == *id) {
                            let erased =
                                i32::try_from(list.ids.len() - at).map_err(|_| DomainError)?;
                            let count = list
                                .count
                                .map(|v| v.checked_sub(erased).ok_or(DomainError))
                                .transpose()?;
                            list.ids.truncate(at);
                            list.count = count;
                        } else {
                            list.count = None;
                            list.ids.clear();
                        }
                        frame.stage = Stage::Complete;
                        return Ok(Some(Event { count: list.count }));
                    }
                    Operation::Replace(old, new) => {
                        if let Some(at) = list.ids.iter().position(|v| v == old) {
                            list.ids[at] = *new;
                        }
                        if list.back == *old {
                            list.back = *new;
                        }
                        frame.stage = Stage::Complete;
                        return Ok(Some(Event { count: list.count }));
                    }
                }
            }
            match &frame.operation {
                Operation::SetBack(id) => {
                    // No callback occurs between assigning back and attachBack.
                    let count = if *id != 0 {
                        delta(list.count, 1)?
                    } else {
                        list.count
                    };
                    list.back = *id;
                    if *id != 0 {
                        list.ids.push_front(*id);
                    }
                    list.count = count;
                }
                Operation::AddNew(id) => {
                    let count = delta(list.count, 1)?;
                    let count = if list.back != 0 {
                        delta(count, 1)?
                    } else {
                        count
                    };
                    list.ids.push_back(*id);
                    if list.back != 0 {
                        list.ids.push_front(list.back);
                    }
                    list.count = count;
                }
                Operation::AddSlice(ids, count) => {
                    // Slices are transactional for evaluated-overflow rejection;
                    // the previous detach event, if any, cannot be rolled back.
                    let mut next = list.clone();
                    for id in ids {
                        if !next.ids.contains(id) {
                            next.ids.push_front(*id);
                        }
                    }
                    let size = i32::try_from(next.ids.len()).map_err(|_| DomainError)?;
                    next.count = Some(
                        if (*count as i64 as u64) < next.ids.len() as u64 || ids.is_empty() {
                            size
                        } else {
                            *count
                        },
                    );
                    attach(&mut next)?;
                    *list = next;
                }
                _ => unreachable!("only compound operations resume after detach"),
            }
            frame.stage = Stage::Complete;
            Ok(Some(Event { count: list.count }))
        }
        pub fn query(
            &self,
            user: u64,
            id: u64,
            back: bool,
            before: i32,
            after: i32,
        ) -> Result<QueryResult, DomainError> {
            let Some(list) = self.list(user) else {
                return Ok(QueryResult::default());
            };
            let mut result = QueryResult {
                count: list.count,
                ..QueryResult::default()
            };
            if let Some(index) = list.ids.iter().position(|&v| v == id) {
                let len = i32::try_from(list.ids.len()).map_err(|_| DomainError)?;
                let have_before = i32::try_from(index).map_err(|_| DomainError)?;
                let have_after = len - have_before;
                let take_before = have_before.min(before);
                let take_after = have_after.min(after.checked_add(1).ok_or(DomainError)?);
                let start = have_before.checked_sub(take_before).ok_or(DomainError)?;
                let end = have_before.checked_add(take_after).ok_or(DomainError)?;
                if start < 0 || end < start || end > len {
                    return Err(DomainError);
                }
                let skipped = have_before.checked_sub(take_before).ok_or(DomainError)?;
                let offset = (-len).checked_add(skipped).ok_or(DomainError)?;
                // The optional calculation is overwritten in C++, but its argument
                // is always evaluated; the lifted add only when count is present.
                let _discarded = delta(list.count, offset)?;
                result.ids = list
                    .ids
                    .range(start as usize..end as usize)
                    .copied()
                    .collect();
                result.skipped_before = Some(skipped);
                result.skipped_after = have_after.checked_sub(take_after).ok_or(DomainError)?;
                result.emits = true;
            } else if back && list.back != 0 {
                result.ids.push_front(list.back);
                result.count = Some(1);
                result.emits = true;
            } else if list.count.is_some() {
                result.emits = true;
            }
            Ok(result)
        }
    }
    impl Frame {
        pub fn new(operation: Operation) -> Self {
            Self {
                operation,
                stage: Stage::Begin,
            }
        }
    }
}
