/* Telegram Desktop Rust migration, GPL-3.0-or-later. data/data_user_photos.cpp,
 * pinned e8b22f48. Notices: https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL */
//! Frozen value-owner ABI. Native code owns callbacks and invokes them only after return.
use self::model::*;
use std::{
    mem::{align_of, size_of},
    ptr,
};

pub struct TgPhotoBuilder {
    owner: UserPhotosSliceBuilder,
}
#[repr(C)]
#[derive(Clone, Copy, Default, Debug, PartialEq, Eq)]
pub struct TgPhotoBuilderKey {
    pub user: u64,
    pub photo: u64,
    pub back: u8,
    pub reserved: [u8; 7],
}
#[repr(C)]
#[derive(Clone, Copy, Default, Debug, PartialEq, Eq)]
pub struct TgPhotoBuilderInfo {
    pub user: u64,
    pub photo: u64,
    pub length: u64,
    pub full: i32,
    pub before: i32,
    pub after: i32,
    pub limit_before: i32,
    pub limit_after: i32,
    pub flags: u8,
    pub back: u8,
    pub reserved: [u8; 2],
}
#[repr(C)]
#[derive(Clone, Copy, Default, Debug, PartialEq, Eq)]
pub struct TgPhotoBuilderResult {
    pub count: i32,
    pub before: i32,
    pub after: i32,
    pub flags: u8,
    pub reserved: [u8; 3],
}
#[repr(C)]
#[derive(Clone, Copy, Default, Debug, PartialEq, Eq)]
pub struct TgPhotoBuilderSlice {
    pub user: u64,
    pub count: i32,
    pub has_count: u8,
    pub has_ids: u8,
    pub reserved: [u8; 2],
}
#[repr(C)]
#[derive(Clone, Copy, Default, Debug, PartialEq, Eq)]
pub struct TgPhotoBuilderTransition {
    pub request: u64,
    pub applied: u8,
    pub has_request: u8,
    pub reserved: [u8; 6],
}
const INVALID: u8 = 255;
const DOMAIN: u8 = 2;
const CAPACITY: u8 = 3;
fn guarded<T>(f: impl FnOnce() -> T) -> T {
    std::panic::catch_unwind(std::panic::AssertUnwindSafe(f))
        .unwrap_or_else(|_| std::process::abort())
}
// Shape checks cannot establish provenance, lifetime, or access; caller guarantees these.
fn span<T>(p: *const T, n: usize, empty_null: bool) -> Option<(usize, usize)> {
    let a = p as usize;
    if p.is_null() {
        return if n == 0 && empty_null {
            Some((0, 0))
        } else {
            None
        };
    }
    if a % align_of::<T>() != 0 {
        return None;
    }
    let bytes = size_of::<T>().checked_mul(n)?;
    if bytes > isize::MAX as usize {
        return None;
    }
    Some((a, a.checked_add(bytes)?))
}
fn valid(s: &[Option<(usize, usize)>]) -> bool {
    for (i, item) in s.iter().enumerate() {
        let Some((a, b)) = *item else { return false };
        if a == b {
            continue;
        }
        for other in &s[..i] {
            let Some((c, d)) = *other else { return false };
            if c != d && a < d && c < b {
                return false;
            }
        }
    }
    true
}
fn wire(t: Transition) -> TgPhotoBuilderTransition {
    TgPhotoBuilderTransition {
        request: t.request.unwrap_or(0),
        applied: u8::from(t.applied),
        has_request: u8::from(t.request.is_some()),
        reserved: [0; 6],
    }
}

/// # Safety
/// Fixed pointers must satisfy the live, aligned, accessible and disjoint contract in the header.
#[no_mangle]
pub unsafe extern "C" fn tg_photo_builder_new(
    key: *const TgPhotoBuilderKey,
    before: i32,
    after: i32,
) -> *mut TgPhotoBuilder {
    guarded(|| {
        if !valid(&[span(key, 1, false)]) {
            return ptr::null_mut();
        }
        // SAFETY: validated shape; caller guarantees a readable live record.
        let k = unsafe { *key };
        if k.back > 1 || k.reserved != [0; 7] {
            return ptr::null_mut();
        }
        let owner = UserPhotosSliceBuilder::new(
            Key {
                user: k.user,
                photo: k.photo,
                back: k.back != 0,
            },
            before,
            after,
        );
        Box::into_raw(Box::new(TgPhotoBuilder { owner }))
    })
}
/// # Safety
/// Owner is null or an exclusively owned live handle returned by new/take, freed exactly once.
#[no_mangle]
pub unsafe extern "C" fn tg_photo_builder_free(owner: *mut TgPhotoBuilder) {
    if owner.is_null() {
        return;
    }
    guarded(|| {
        if !valid(&[span(owner, 1, false)]) {
            std::process::abort();
        } // SAFETY: caller transfers the uniquely owned allocation.
        drop(unsafe { Box::from_raw(owner) });
    });
}
/// # Safety
/// Source must be an exclusively accessible live handle with valid shape.
#[no_mangle]
pub unsafe extern "C" fn tg_photo_builder_take(source: *mut TgPhotoBuilder) -> *mut TgPhotoBuilder {
    guarded(|| {
        if !valid(&[span(source, 1, false)]) {
            return ptr::null_mut();
        } // SAFETY: caller guarantees exclusive live handle.
        let owner = unsafe { &mut *source }.owner.take_for_move();
        Box::into_raw(Box::new(TgPhotoBuilder { owner }))
    })
}
/// # Safety
/// Handles must be live and exclusively accessible; distinct handles must be disjoint.
#[no_mangle]
pub unsafe extern "C" fn tg_photo_builder_move_into(
    destination: *mut TgPhotoBuilder,
    source: *mut TgPhotoBuilder,
) -> u8 {
    guarded(|| {
        if destination == source {
            return if valid(&[span(destination, 1, false)]) {
                0
            } else {
                INVALID
            };
        }
        if !valid(&[span(destination, 1, false), span(source, 1, false)]) {
            return INVALID;
        }
        // SAFETY: disjoint shapes checked; caller guarantees two live exclusive handles.
        let (dst, src) = unsafe { (&mut *destination, &mut *source) };
        dst.owner = src.owner.take_for_move();
        0
    })
}
/// # Safety
/// Owner and output must be live, properly accessible, and disjoint as in the header.
#[no_mangle]
pub unsafe extern "C" fn tg_photo_builder_info(
    owner: *const TgPhotoBuilder,
    out: *mut TgPhotoBuilderInfo,
) -> u8 {
    guarded(|| {
        if !valid(&[span(owner, 1, false), span(out, 1, false)]) {
            return INVALID;
        }
        // SAFETY: shapes disjoint; caller guarantees live readable owner and writable output.
        let v = unsafe { &*owner }.owner.view();
        let result = TgPhotoBuilderInfo {
            user: v.key.user,
            photo: v.key.photo,
            length: v.ids.len() as u64,
            full: v.full.unwrap_or(0),
            before: v.before.unwrap_or(0),
            after: v.after,
            limit_before: v.limit_before,
            limit_after: v.limit_after,
            flags: u8::from(v.full.is_some()) | (u8::from(v.before.is_some()) << 1),
            back: u8::from(v.key.back),
            reserved: [0; 2],
        };
        // SAFETY: output validated and caller guarantees writable storage.
        unsafe { out.write(result) };
        0
    })
}
/// # Safety
/// Owner, full-capacity output array and written pointer satisfy the header's live and disjoint contract.
#[no_mangle]
pub unsafe extern "C" fn tg_photo_builder_copy_ids(
    owner: *const TgPhotoBuilder,
    out: *mut u64,
    capacity: usize,
    written: *mut usize,
) -> u8 {
    guarded(|| {
        if !valid(&[
            span(owner, 1, false),
            span(out, capacity, true),
            span(written, 1, false),
        ]) {
            return INVALID;
        }
        // SAFETY: caller guarantees readable owner; no overlapping output spans.
        let ids = unsafe { &*owner }.owner.view().ids;
        if capacity < ids.len() {
            return CAPACITY;
        }
        // SAFETY: caller provides full writable capacity and disjoint storage; zero copies avoid null dereference.
        unsafe {
            if !ids.is_empty() {
                ptr::copy_nonoverlapping(ids.as_ptr(), out, ids.len());
            }
            written.write(ids.len());
        }
        0
    })
}
/// # Safety
/// Owner and output satisfy the live, accessible and disjoint header contract.
#[no_mangle]
pub unsafe extern "C" fn tg_photo_builder_matches_user(
    owner: *const TgPhotoBuilder,
    user: u64,
    out: *mut u8,
) -> u8 {
    guarded(|| {
        if !valid(&[span(owner, 1, false), span(out, 1, false)]) {
            return INVALID;
        }
        // SAFETY: caller guarantees live readable owner and writable disjoint output.
        unsafe { out.write(u8::from((*owner).owner.matches_user(user))) };
        0
    })
}
/// # Safety
/// All selected spans must be live, accessible and disjoint as specified by the header.
#[no_mangle]
pub unsafe extern "C" fn tg_photo_builder_result(
    owner: *mut TgPhotoBuilder,
    input: *const TgPhotoBuilderResult,
    ids: *const u64,
    length: usize,
    out: *mut TgPhotoBuilderTransition,
) -> u8 {
    guarded(|| {
        if !valid(&[
            span(owner, 1, false),
            span(input, 1, false),
            span(out, 1, false),
            span(ids, length, true),
        ]) {
            return INVALID;
        }
        // SAFETY: fixed record is readable and disjoint by caller contract and shape checks.
        let r = unsafe { *input };
        if r.flags & !3 != 0 || r.reserved != [0; 3] {
            return INVALID;
        }
        if length > i32::MAX as usize {
            return DOMAIN;
        }
        // SAFETY: selected array has checked geometry; caller guarantees readable storage. Empty uses a static slice.
        let values = if length == 0 {
            &[]
        } else {
            // SAFETY: selected nonempty span has valid geometry and caller guarantees readable elements.
            unsafe { std::slice::from_raw_parts(ids, length) }
        };
        // SAFETY: exclusive live owner, disjoint from input and output per contract.
        let result = unsafe { &mut *owner }.owner.result_update(
            (r.flags & 1 != 0).then_some(r.count),
            values,
            (r.flags & 2 != 0).then_some(r.before),
            r.after,
        );
        match result {
            Ok(t) => {
                // SAFETY: output is writable and disjoint.
                unsafe { out.write(wire(t)) };
                0
            }
            Err(_) => DOMAIN,
        }
    })
}
/// # Safety
/// Fixed spans and any selected IDs must be live, accessible and disjoint per the header.
#[no_mangle]
pub unsafe extern "C" fn tg_photo_builder_slice(
    owner: *mut TgPhotoBuilder,
    input: *const TgPhotoBuilderSlice,
    ids: *const u64,
    length: usize,
    out: *mut TgPhotoBuilderTransition,
) -> u8 {
    guarded(|| {
        let fixed = [
            span(owner, 1, false),
            span(input, 1, false),
            span(out, 1, false),
        ];
        if !valid(&fixed) {
            return INVALID;
        }
        // SAFETY: fixed record and owner are live per caller; only shared access so far.
        let r = unsafe { *input };
        if r.has_count > 1 || r.has_ids > 1 || r.reserved != [0; 2] {
            return INVALID;
        }
        // SAFETY: fixed owner is live, and only shared access is taken here.
        let matched = unsafe { &*owner }.owner.matches_user(r.user);
        if matched && r.has_ids != 0 {
            if !valid(&[fixed[0], fixed[1], fixed[2], span(ids, length, true)]) {
                return INVALID;
            }
            if length > i32::MAX as usize {
                return DOMAIN;
            }
        }
        // SAFETY: selected array validated above and readable by caller contract; ignored arrays are never inspected.
        let values = if matched && r.has_ids != 0 {
            Some(if length == 0 {
                &[][..]
            } else {
                // SAFETY: selected nonempty span has valid geometry and caller guarantees readable elements.
                unsafe { std::slice::from_raw_parts(ids, length) }
            })
        } else {
            None
        };
        // SAFETY: exclusive owner and disjoint selected inputs guaranteed by caller and checked geometry.
        let result = unsafe { &mut *owner }.owner.slice_update(
            r.user,
            values,
            (r.has_count != 0).then_some(r.count),
        );
        match result {
            Ok(t) => {
                // SAFETY: output is writable and disjoint.
                unsafe { out.write(wire(t)) };
                0
            }
            Err(_) => DOMAIN,
        }
    })
}
/// # Safety
/// Owner and output must be live, exclusively accessible and disjoint.
#[no_mangle]
pub unsafe extern "C" fn tg_photo_builder_check(
    owner: *mut TgPhotoBuilder,
    out: *mut TgPhotoBuilderTransition,
) -> u8 {
    guarded(|| {
        if !valid(&[span(owner, 1, false), span(out, 1, false)]) {
            return INVALID;
        }
        // SAFETY: owner is exclusively accessible and output disjoint under caller contract.
        let request = unsafe { &mut *owner }.owner.check();
        // SAFETY: caller guarantees writable output.
        unsafe {
            out.write(wire(Transition {
                applied: true,
                request,
            }))
        };
        0
    })
}

mod model {
    #[derive(Debug, PartialEq, Eq)]
    pub struct Key {
        pub user: u64,
        pub photo: u64,
        pub back: bool,
    }
    #[derive(Debug, PartialEq, Eq)]
    pub enum Error {
        TooManyIds,
        Overflow,
    }
    #[derive(Debug, PartialEq, Eq)]
    pub struct Transition {
        pub applied: bool,
        pub request: Option<u64>,
    }
    /// Borrowed observations; callers release this borrow before applying callbacks.
    pub struct View<'a> {
        pub key: &'a Key,
        pub ids: &'a [u64],
        pub full: Option<i32>,
        pub before: Option<i32>,
        pub after: i32,
        pub limit_before: i32,
        pub limit_after: i32,
    }
    #[derive(Debug)]
    pub struct UserPhotosSliceBuilder {
        key: Key,
        ids: Vec<u64>,
        full: Option<i32>,
        before: Option<i32>,
        after: i32,
        limit_before: i32,
        limit_after: i32,
    }
    impl UserPhotosSliceBuilder {
        /// Native codecs can avoid materializing an ignored borrowed deque.
        pub fn matches_user(&self, user: u64) -> bool {
            self.key.user == user
        }
        pub fn view(&self) -> View<'_> {
            View {
                key: &self.key,
                ids: &self.ids,
                full: self.full,
                before: self.before,
                after: self.after,
                limit_before: self.limit_before,
                limit_after: self.limit_after,
            }
        }
        pub fn new(key: Key, limit_before: i32, limit_after: i32) -> Self {
            Self {
                key,
                ids: Vec::new(),
                full: None,
                before: None,
                after: 0,
                limit_before,
                limit_after,
            }
        }
        pub fn take_for_move(&mut self) -> Self {
            Self {
                key: Key {
                    user: self.key.user,
                    photo: self.key.photo,
                    back: self.key.back,
                },
                ids: std::mem::take(&mut self.ids),
                full: self.full,
                before: self.before,
                after: self.after,
                limit_before: self.limit_before,
                limit_after: self.limit_after,
            }
        }
        pub fn result_update(
            &mut self,
            count: Option<i32>,
            ids: &[u64],
            _ignored_before: Option<i32>,
            after: i32,
        ) -> Result<Transition, Error> {
            self.merge(count, ids, after)
        }
        pub fn slice_update(
            &mut self,
            user: u64,
            ids: Option<&[u64]>,
            count: Option<i32>,
        ) -> Result<Transition, Error> {
            if !self.matches_user(user) {
                return Ok(Transition {
                    applied: false,
                    request: None,
                });
            }
            let ids = ids.unwrap_or(&[]);
            let len = i32::try_from(ids.len()).map_err(|_| Error::TooManyIds)?;
            if let Some(count) = count {
                count.checked_sub(len).ok_or(Error::Overflow)?;
            }
            self.merge(count, ids, 0)
        }
        fn merge(
            &mut self,
            count: Option<i32>,
            ids: &[u64],
            after: i32,
        ) -> Result<Transition, Error> {
            let len = i32::try_from(ids.len()).map_err(|_| Error::TooManyIds)?;
            let new_before = if ids.is_empty() {
                None
            } else if let Some(full) = count.or(self.full) {
                Some(
                    full.checked_sub(after)
                        .and_then(|x| x.checked_sub(len))
                        .ok_or(Error::Overflow)?,
                )
            } else {
                None
            };
            if ids.is_empty() {
                if self.full != count {
                    self.full = count;
                    if count.is_some_and(|v| (v as u64) <= self.ids.len() as u64) {
                        self.full = Some(self.ids.len() as i32);
                        self.before = Some(0);
                        self.after = 0;
                    }
                }
            } else {
                if count.is_some() {
                    self.full = count;
                }
                self.after = after;
                self.ids.clear();
                self.ids.extend_from_slice(ids);
                if let Some(before) = new_before {
                    self.before = Some(before);
                }
            }
            Ok(Transition {
                applied: true,
                request: self.trim(),
            })
        }
        pub fn check(&mut self) -> Option<u64> {
            self.trim()
        }
        fn trim(&mut self) -> Option<u64> {
            let len = self.ids.len() as i64;
            let index = self
                .ids
                .iter()
                .position(|id| *id == self.key.photo)
                .unwrap_or(self.ids.len()) as i64;
            let begin = index - i64::from(self.limit_before);
            let end = len - index - i64::from(self.limit_after) - 1;
            let remaining = len - end.max(0);
            assert!(remaining >= 0 && begin <= remaining);
            if end > 0 {
                self.ids.truncate(remaining as usize);
                self.after = (i64::from(self.after) + end) as i32;
            }
            if begin > 0 {
                self.ids.drain(..begin as usize);
                if let Some(before) = &mut self.before {
                    *before = (i64::from(*before) + begin) as i32;
                }
                None
            } else if begin < 0 && self.before.map_or(true, |v| v > 0) {
                Some(self.ids.first().copied().unwrap_or(0))
            } else {
                None
            }
        }
    }
}
