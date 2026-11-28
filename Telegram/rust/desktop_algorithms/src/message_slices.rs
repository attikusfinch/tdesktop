/* Telegram Desktop Rust migration, GPL-3.0-or-later. Derived from
 * data/data_sparse_ids.{h,cpp} and data/data_abstract_sparse_ids.h at
 * e8b22f48c1ba4900473b6982842e97a05c58ce2b. Original notices:
 * https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL */
use self::algorithm::{self as core, FullMsgId, Key, Slice, SparseIdsMergedSlice};
use std::{
    mem::{align_of, size_of},
    panic::{catch_unwind, AssertUnwindSafe},
    ptr,
};

const INVALID: u8 = 255;
const DOMAIN: u8 = 2;
#[repr(C)]
#[derive(Clone, Copy, Default, Debug, PartialEq, Eq)]
pub struct TgMergedKey {
    pub peer: u64,
    pub topic: i64,
    pub monoforum: u64,
    pub migrated: u64,
    pub universal: i64,
}
#[repr(C)]
#[derive(Clone, Copy, Default, Debug, PartialEq, Eq)]
pub struct TgMergedFullId {
    pub peer: u64,
    pub message: i64,
}
#[repr(C)]
#[derive(Clone, Copy)]
pub struct TgMergedSliceInput {
    pub ids: *const i64,
    pub length: usize,
    pub full: i32,
    pub before: i32,
    pub after: i32,
    pub flags: u32,
}
#[repr(C)]
pub struct TgMergedInput {
    pub key: TgMergedKey,
    pub part: TgMergedSliceInput,
    pub migrated: TgMergedSliceInput,
    pub kind: u32,
    pub flags: u32,
}
#[repr(C)]
#[derive(Clone, Copy, Default, Debug, PartialEq, Eq)]
pub struct TgMergedOptionalInt {
    pub value: i32,
    pub present: u8,
    pub reserved: [u8; 3],
}
#[repr(C)]
#[derive(Clone, Copy, Default, Debug, PartialEq, Eq)]
pub struct TgMergedOptionalId {
    pub id: TgMergedFullId,
    pub present: u8,
    pub reserved: [u8; 7],
}
#[repr(C)]
#[derive(Clone, Copy, Default, Debug, PartialEq, Eq)]
pub struct TgMergedMapping {
    pub part_key: i64,
    pub migrated_key: i64,
    pub id: TgMergedFullId,
}
pub struct TgMergedSlice {
    value: SparseIdsMergedSlice,
}
impl From<TgMergedKey> for Key {
    fn from(k: TgMergedKey) -> Self {
        Self {
            peer: k.peer,
            topic: k.topic,
            monoforum: k.monoforum,
            migrated: k.migrated,
            universal: k.universal,
        }
    }
}
impl From<Key> for TgMergedKey {
    fn from(k: Key) -> Self {
        Self {
            peer: k.peer,
            topic: k.topic,
            monoforum: k.monoforum,
            migrated: k.migrated,
            universal: k.universal,
        }
    }
}
impl From<FullMsgId> for TgMergedFullId {
    fn from(v: FullMsgId) -> Self {
        Self {
            peer: v.peer,
            message: v.message,
        }
    }
}
impl From<TgMergedFullId> for FullMsgId {
    fn from(v: TgMergedFullId) -> Self {
        Self {
            peer: v.peer,
            message: v.message,
        }
    }
}
fn optional(v: Option<i32>) -> TgMergedOptionalInt {
    match v {
        Some(value) => TgMergedOptionalInt {
            value,
            present: 1,
            reserved: [0; 3],
        },
        None => TgMergedOptionalInt::default(),
    }
}
fn guard(f: impl FnOnce() -> u8) -> u8 {
    catch_unwind(AssertUnwindSafe(f)).unwrap_or_else(|_| std::process::abort())
}
// Address checks establish only known ranges, not allocation validity or provenance.
fn span<T>(p: *const T, n: usize, empty_null: bool) -> Option<(usize, usize)> {
    let start = p as usize;
    if n == 0 && empty_null && p.is_null() {
        return Some((0, 0));
    }
    if p.is_null() || !start.is_multiple_of(align_of::<T>()) {
        return None;
    }
    let bytes = size_of::<T>().checked_mul(n)?;
    if bytes > isize::MAX as usize {
        return None;
    }
    Some((start, start.checked_add(bytes)?))
}
fn overlap(a: (usize, usize), b: (usize, usize)) -> bool {
    a.0 < a.1 && b.0 < b.1 && a.0 < b.1 && b.0 < a.1
}
fn checked<T, U>(input: *const T, output: *mut U) -> bool {
    match (span(input, 1, false), span(output.cast_const(), 1, false)) {
        (Some(a), Some(b)) => !overlap(a, b),
        _ => false,
    }
}
fn record_shape(r: TgMergedSliceInput, out: (usize, usize)) -> Result<(), u8> {
    if r.flags & !7 != 0 {
        return Err(INVALID);
    }
    if r.length > i32::MAX as usize {
        return Err(DOMAIN);
    }
    let range = span(r.ids, r.length, true).ok_or(INVALID)?;
    if overlap(range, out) {
        return Err(INVALID);
    }
    Ok(())
}
unsafe fn copy_record(r: TgMergedSliceInput) -> Slice {
    let ids = if r.length == 0 {
        Vec::new()
    } else {
        // SAFETY: caller validated shape; initialized single-allocation range is the ABI caller's obligation.
        unsafe { std::slice::from_raw_parts(r.ids, r.length) }.to_vec()
    };
    Slice {
        ids,
        full: (r.flags & 1 != 0).then_some(r.full),
        before: (r.flags & 2 != 0).then_some(r.before),
        after: (r.flags & 4 != 0).then_some(r.after),
    }
}
/// Creates an owned snapshot from the selected input records.
/// # Safety
/// All pointers must meet the lifetime, initialization, disjointness and ownership rules in tg_merged_slice.h.
#[unsafe(no_mangle)]
pub unsafe extern "C" fn tg_merged_slice_new(
    input: *const TgMergedInput,
    result: *mut *mut TgMergedSlice,
) -> u8 {
    guard(|| {
        if !checked(input, result) {
            return INVALID;
        }

        let out = span(result.cast_const(), 1, false).unwrap();
        // SAFETY: the outer record is valid under the ABI contract; read only selected fields.
        let (key, kind, flags) = unsafe {
            (
                ptr::addr_of!((*input).key).read(),
                ptr::addr_of!((*input).kind).read(),
                ptr::addr_of!((*input).flags).read(),
            )
        };
        if kind > 2 || (kind != 1 && flags != 0) || (kind == 1 && flags & !1 != 0) {
            return INVALID;
        }
        // SAFETY: used records are initialized in the valid outer input; ignored records are never read.
        let part = if kind != 0 {
            // SAFETY: selected record is initialized in the valid outer input.
            Some(unsafe { ptr::addr_of!((*input).part).read() })
        } else {
            None
        };
        // SAFETY: the migrated record is read only when selected and is initialized by contract.
        let migrated = if kind == 1 && flags & 1 != 0 {
            // SAFETY: selected record is initialized in the valid outer input.
            Some(unsafe { ptr::addr_of!((*input).migrated).read() })
        } else {
            None
        };
        for r in [part, migrated].into_iter().flatten() {
            if let Err(e) = record_shape(r, out) {
                return e;
            }
        }
        let key = key.into();
        // SAFETY: all selected arrays were validated before any array read or allocation.
        let value = unsafe {
            match kind {
                0 => Ok(SparseIdsMergedSlice::new(key)),
                1 => SparseIdsMergedSlice::sorted(
                    key,
                    copy_record(part.unwrap()),
                    migrated.map(|r| copy_record(r)),
                ),
                _ => SparseIdsMergedSlice::unsorted(key, copy_record(part.unwrap())),
            }
        };
        let value = match value {
            Ok(v) => v,
            Err(_) => return DOMAIN,
        };
        let handle = Box::into_raw(Box::new(TgMergedSlice { value }));
        // SAFETY: result is aligned, writable and disjoint from known inputs as required by caller.
        unsafe { result.write(handle) };
        0
    })
}
/// Clones an immutable snapshot.
/// # Safety
/// Handle and output obey the lifetime and disjointness contract in tg_merged_slice.h.
#[unsafe(no_mangle)]
pub unsafe extern "C" fn tg_merged_slice_clone(
    state: *const TgMergedSlice,
    result: *mut *mut TgMergedSlice,
) -> u8 {
    guard(|| {
        if !checked(state, result) {
            return INVALID;
        }
        // SAFETY: state is a live immutable handle per caller; result was checked and is exclusively writable.
        let value = unsafe { (*state).value.clone() };
        let handle = Box::into_raw(Box::new(TgMergedSlice { value }));
        // SAFETY: validated output, disjoint from the live owner and its hidden allocations by contract.
        unsafe { result.write(handle) };
        0
    })
}
/// Destroys a snapshot; null is a no-op.
/// # Safety
/// A non-null pointer must be the uniquely owned live handle and no accesses may overlap destruction.
#[unsafe(no_mangle)]
pub unsafe extern "C" fn tg_merged_slice_free(state: *mut TgMergedSlice) {
    if state.is_null() {
        return;
    }
    if span(state.cast_const(), 1, false).is_none() {
        std::process::abort();
    }
    guard(|| {
        // SAFETY: caller transfers the exact live Box allocation once.
        drop(unsafe { Box::from_raw(state) });
        0
    });
}
/// Transfers IDs to an existing owner, retaining the source's count metadata.
/// # Safety
/// Both pointers must be exact live owners with exclusive access for this call,
/// obeying tg_merged_slice_lifecycle.h. Destruction, reads, clones and other moves
/// may not overlap this call. Exact self-move is supported.
#[unsafe(no_mangle)]
pub unsafe extern "C" fn tg_merged_slice_move_into(
    destination: *mut TgMergedSlice,
    source: *mut TgMergedSlice,
) -> u8 {
    guard(|| {
        let (Some(dst), Some(src)) = (
            span(destination.cast_const(), 1, false),
            span(source.cast_const(), 1, false),
        ) else {
            return INVALID;
        };
        if destination == source {
            return 0;
        }
        if overlap(dst, src) {
            return INVALID;
        }
        // SAFETY: shape checks exclude outer overlap; caller guarantees the exact
        // distinct live owner and exclusive access, including its owned vectors.
        let moved = unsafe { (*source).value.take_for_move() };
        // SAFETY: destination is a distinct live exclusively accessed owner.
        // Replacing it drops its old independently owned vectors after transfer.
        unsafe { (*destination).value = moved };
        0
    })
}
macro_rules! state_query { ($name:ident, $out:ty, ($($arg:ident : $ty:ty),*), $body:expr) => {
    #[doc = "Reads an immutable snapshot.\n\n# Safety\nPointers and handle must obey the lifetime, initialization and disjointness rules in tg_merged_slice.h."]
    #[unsafe(no_mangle)] pub unsafe extern "C" fn $name(state:*const TgMergedSlice, $($arg:$ty,)* result:*mut $out)->u8 { guard(|| {
        if !checked(state,result) { return INVALID; }
        // SAFETY: checked address ranges and caller guarantees a live immutable owner.
        let value=unsafe { &(*state).value };
        let value: Result<$out,u8> = ($body)(value, $($arg),*);
        match value { Ok(v)=> { // SAFETY: output shape is valid and caller guarantees exclusive writable allocation disjoint from owner memory.
            unsafe { result.write(v) }; 0 }, Err(e)=>e }
    }) }
}; }
state_query!(
    tg_merged_slice_key,
    TgMergedKey,
    (),
    |v: &SparseIdsMergedSlice| Ok(v.key().into())
);
state_query!(tg_merged_slice_count,TgMergedOptionalInt,(kind:u32), |v:&SparseIdsMergedSlice,k| { let x=match k { 0=>v.full_count(),1=>v.skipped_before(),2=>v.skipped_after(),_=>return Err(INVALID) }; x.map(optional).map_err(|_|DOMAIN) });
state_query!(tg_merged_slice_size, i32, (), |v: &SparseIdsMergedSlice| v
    .size()
    .map_err(|_| DOMAIN));
state_query!(tg_merged_slice_get,TgMergedFullId,(index:i32), |v:&SparseIdsMergedSlice,i| v.get(i).map(Into::into).map_err(|_|DOMAIN));
state_query!(tg_merged_slice_index_of,TgMergedOptionalInt,(id:TgMergedFullId), |v:&SparseIdsMergedSlice,id:TgMergedFullId| v.index_of(id.into()).map(optional).map_err(|_|DOMAIN));
state_query!(tg_merged_slice_nearest,TgMergedOptionalId,(id:i64), |v:&SparseIdsMergedSlice,id| v.nearest(id).map(|x| match x {Some(id)=>TgMergedOptionalId {id:id.into(),present:1,reserved:[0;7]},None=>TgMergedOptionalId::default()}).map_err(|_|DOMAIN));
/// Computes the distance between two keys.
/// # Safety
/// All pointers obey tg_merged_slice.h, including output disjointness from all inputs and owner allocations.
#[unsafe(no_mangle)]
pub unsafe extern "C" fn tg_merged_slice_distance(
    state: *const TgMergedSlice,
    a: *const TgMergedKey,
    b: *const TgMergedKey,
    result: *mut TgMergedOptionalInt,
) -> u8 {
    guard(|| {
        if !checked(state, result) || !checked(a, result) || !checked(b, result) {
            return INVALID;
        }
        // SAFETY: all pointer shapes and output overlaps checked; caller guarantees live initialized objects.
        let (v, a, b) = unsafe { (&(*state).value, Key::from(a.read()), Key::from(b.read())) };
        match v.distance(&a, &b) {
            Ok(x) => {
                // SAFETY: output is validated and exclusively writable by contract.
                unsafe { result.write(optional(x)) };
                0
            }
            Err(_) => DOMAIN,
        }
    })
}
/// Applies native key normalization.
/// # Safety
/// Input and output pointers obey tg_merged_slice.h and are disjoint.
#[unsafe(no_mangle)]
pub unsafe extern "C" fn tg_merged_key_normalize(
    key: *const TgMergedKey,
    result: *mut TgMergedKey,
) -> u8 {
    guard(|| {
        if !checked(key, result) {
            return INVALID;
        }
        // SAFETY: input and output shapes are checked; caller guarantees initialized input and writable output.
        let k = unsafe { key.read() };
        let v = Key::new(k.peer, k.topic, k.monoforum, k.migrated, k.universal);
        // SAFETY: output is disjoint and exclusively writable by contract.
        unsafe { result.write(v.into()) };
        0
    })
}
/// Computes the three native key mappings.
/// # Safety
/// Input and output pointers obey tg_merged_slice.h and are disjoint.
#[unsafe(no_mangle)]
pub unsafe extern "C" fn tg_merged_key_map(
    key: *const TgMergedKey,
    result: *mut TgMergedMapping,
) -> u8 {
    guard(|| {
        if !checked(key, result) {
            return INVALID;
        }
        // SAFETY: the input is aligned and initialized by contract.
        let k: Key = unsafe { key.read() }.into();
        let (Ok(migrated_key), Ok(id)) = (core::migrated_key(&k), core::compute_id(&k)) else {
            return DOMAIN;
        };
        let v = TgMergedMapping {
            part_key: core::part_key(&k),
            migrated_key,
            id: id.into(),
        };
        // SAFETY: output shape and overlap checked; caller guarantees writable memory.
        unsafe { result.write(v) };
        0
    })
}

mod algorithm {
    /*
    This file is part of Telegram Desktop,
    the official desktop application for the Telegram messaging service.

    For license and copyright information please follow this link:
    https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
    */
    //! Message-specific immutable port of data/data_sparse_ids.{h,cpp} and
    //! data/data_abstract_sparse_ids.h at e8b22f48c1ba4900473b6982842e97a05c58ce2b.
    //! Undefined native dereferences, arithmetic and index operations return `DomainError`.

    const SERVER_MAX: i64 = 1 << 56;

    #[derive(Clone, Copy, Debug, PartialEq, Eq)]
    pub struct DomainError;

    #[derive(Clone, Copy, Debug, PartialEq, Eq)]
    pub struct Key {
        pub peer: u64,
        pub topic: i64,
        pub monoforum: u64,
        pub migrated: u64,
        pub universal: i64,
    }

    impl Key {
        pub fn new(peer: u64, topic: i64, monoforum: u64, migrated: u64, universal: i64) -> Self {
            Self {
                peer,
                topic,
                monoforum,
                migrated: if topic != 0 || monoforum != 0 {
                    0
                } else {
                    migrated
                },
                universal,
            }
        }
    }

    #[derive(Clone, Copy, Debug, PartialEq, Eq)]
    pub struct FullMsgId {
        pub peer: u64,
        pub message: i64,
    }

    /// Input records; sorted construction sorts and deduplicates IDs, unsorted does not.
    #[derive(Clone, Debug, Default)]
    pub struct Slice {
        pub ids: Vec<i64>,
        pub full: Option<i32>,
        pub before: Option<i32>,
        pub after: Option<i32>,
    }

    impl Slice {
        fn take_for_move(&mut self) -> Self {
            Self {
                ids: std::mem::take(&mut self.ids),
                full: self.full,
                before: self.before,
                after: self.after,
            }
        }
        fn validate(&self) -> Result<(), DomainError> {
            i32::try_from(self.ids.len())
                .map(|_| ())
                .map_err(|_| DomainError)
        }
        fn size(&self) -> i32 {
            self.ids.len() as i32
        }
        fn index_of(&self, id: i64) -> Option<i32> {
            self.ids.iter().position(|&x| x == id).map(|i| i as i32)
        }
        fn nearest(&self, id: i64) -> Option<i64> {
            let index = self.ids.partition_point(|&x| x < id);
            self.ids.get(index).or_else(|| self.ids.last()).copied()
        }
        fn get(&self, index: i32) -> Result<i64, DomainError> {
            usize::try_from(index)
                .ok()
                .and_then(|i| self.ids.get(i))
                .copied()
                .ok_or(DomainError)
        }
    }

    #[derive(Clone, Debug)]
    enum Mode {
        Sorted {
            part: Slice,
            migrated: Option<Slice>,
        },
        Unsorted(Slice),
    }

    /// One owned snapshot. Generic slices and reactive viewers remain native.
    #[derive(Clone, Debug)]
    pub struct SparseIdsMergedSlice {
        key: Key,
        mode: Mode,
    }

    pub fn part_key(key: &Key) -> i64 {
        if key.universal < 0 {
            1
        } else {
            key.universal
        }
    }
    pub fn migrated_key(key: &Key) -> Result<i64, DomainError> {
        if key.universal < 0 {
            SERVER_MAX.checked_add(key.universal).ok_or(DomainError)
        } else if key.universal > 0 {
            Ok(SERVER_MAX - 1)
        } else {
            Ok(0)
        }
    }
    pub fn compute_id(key: &Key) -> Result<FullMsgId, DomainError> {
        if key.universal >= 0 {
            Ok(compute_id_for(key.peer, key.universal))
        } else {
            Ok(compute_id_for(
                key.migrated,
                SERVER_MAX.checked_add(key.universal).ok_or(DomainError)?,
            ))
        }
    }
    pub fn compute_id_for(peer: u64, message: i64) -> FullMsgId {
        FullMsgId { peer, message }
    }
    pub fn is_from_slice(peer: u64, id: FullMsgId) -> bool {
        peer == id.peer
    }
    pub fn migrated_slice(key: &Key) -> Option<Slice> {
        (key.migrated != 0).then(Slice::default)
    }
    fn server(id: i64) -> bool {
        id > 0 && id < SERVER_MAX
    }
    fn add(a: Option<i32>, b: Option<i32>) -> Result<Option<i32>, DomainError> {
        match (a, b) {
            (Some(a), Some(b)) => Ok(Some(a.checked_add(b).ok_or(DomainError)?)),
            _ => Ok(None),
        }
    }

    impl SparseIdsMergedSlice {
        /// Transfer IDs while retaining the source key, mode and optional counts.
        /// Matches the bounded pinned MSVC original move observations; self-move is
        /// handled by the caller before obtaining distinct mutable owners.
        pub fn take_for_move(&mut self) -> Self {
            let mode = match &mut self.mode {
                Mode::Sorted { part, migrated } => Mode::Sorted {
                    part: part.take_for_move(),
                    migrated: migrated.as_mut().map(Slice::take_for_move),
                },
                Mode::Unsorted(slice) => Mode::Unsorted(slice.take_for_move()),
            };
            Self {
                key: self.key,
                mode,
            }
        }
        pub fn new(key: Key) -> Self {
            Self {
                key,
                mode: Mode::Sorted {
                    part: Slice::default(),
                    migrated: migrated_slice(&key),
                },
            }
        }
        pub fn sorted(
            key: Key,
            mut part: Slice,
            mut migrated: Option<Slice>,
        ) -> Result<Self, DomainError> {
            part.validate()?;
            if let Some(m) = &migrated {
                m.validate()?;
            }
            part.ids.sort_unstable();
            part.ids.dedup();
            if let Some(m) = &mut migrated {
                m.ids.sort_unstable();
                m.ids.dedup();
            }
            Ok(Self {
                key,
                mode: Mode::Sorted { part, migrated },
            })
        }
        pub fn unsorted(key: Key, slice: Slice) -> Result<Self, DomainError> {
            slice.validate()?;
            Ok(Self {
                key,
                mode: Mode::Unsorted(slice),
            })
        }
        pub fn key(&self) -> Key {
            self.key
        }
        fn isolated_part(&self, part: &Slice, migrated: &Option<Slice>) -> bool {
            server(self.key.universal) && (migrated.is_none() || part.before != Some(0))
        }
        fn isolated_migrated(&self, migrated: &Option<Slice>) -> Result<bool, DomainError> {
            let id = SERVER_MAX
                .checked_add(self.key.universal)
                .ok_or(DomainError)?;
            if server(id) {
                Ok(migrated.as_ref().ok_or(DomainError)?.after != Some(0))
            } else {
                Ok(false)
            }
        }
        fn migrated_size(
            &self,
            part: &Slice,
            migrated: &Option<Slice>,
        ) -> Result<i32, DomainError> {
            if self.isolated_part(part, migrated) {
                Ok(0)
            } else {
                Ok(migrated.as_ref().ok_or(DomainError)?.size())
            }
        }
        pub fn full_count(&self) -> Result<Option<i32>, DomainError> {
            match &self.mode {
                Mode::Unsorted(s) => Ok(s.full),
                Mode::Sorted { part, migrated } => {
                    add(part.full, migrated.as_ref().map_or(Some(0), |m| m.full))
                }
            }
        }
        pub fn skipped_before(&self) -> Result<Option<i32>, DomainError> {
            match &self.mode {
                Mode::Unsorted(s) => Ok(s.before),
                Mode::Sorted { part, migrated } => {
                    let a = if self.isolated_migrated(migrated)? {
                        Some(0)
                    } else {
                        part.before
                    };
                    let b = migrated.as_ref().map_or(Some(0), |m| {
                        if self.isolated_part(part, migrated) {
                            m.full
                        } else {
                            m.before
                        }
                    });
                    add(a, b)
                }
            }
        }
        pub fn skipped_after(&self) -> Result<Option<i32>, DomainError> {
            match &self.mode {
                Mode::Unsorted(s) => Ok(s.after),
                Mode::Sorted { part, migrated } => {
                    let a = if self.isolated_migrated(migrated)? {
                        part.full
                    } else {
                        part.after
                    };
                    let b = if self.isolated_part(part, migrated) {
                        Some(0)
                    } else {
                        migrated.as_ref().ok_or(DomainError)?.after
                    };
                    add(a, b)
                }
            }
        }
        pub fn index_of(&self, id: FullMsgId) -> Result<Option<i32>, DomainError> {
            match &self.mode {
                Mode::Unsorted(s) => Ok(s.index_of(id.message)),
                Mode::Sorted { part, migrated } => {
                    if is_from_slice(self.key.peer, id) {
                        let index = part.index_of(id.message);
                        let size = self.migrated_size(part, migrated)?;
                        add(index, Some(size))
                    } else if self.isolated_part(part, migrated) {
                        Ok(None)
                    } else {
                        Ok(migrated
                            .as_ref()
                            .filter(|_| is_from_slice(self.key.migrated, id))
                            .and_then(|m| m.index_of(id.message)))
                    }
                }
            }
        }
        pub fn size(&self) -> Result<i32, DomainError> {
            match &self.mode {
                Mode::Unsorted(s) => Ok(s.size()),
                Mode::Sorted { part, migrated } => {
                    let a = if self.isolated_part(part, migrated) {
                        0
                    } else {
                        self.migrated_size(part, migrated)?
                    };
                    let b = if self.isolated_migrated(migrated)? {
                        0
                    } else {
                        part.size()
                    };
                    a.checked_add(b).ok_or(DomainError)
                }
            }
        }
        pub fn get(&self, index: i32) -> Result<FullMsgId, DomainError> {
            if index < 0 || index >= self.size()? {
                return Err(DomainError);
            }
            match &self.mode {
                Mode::Unsorted(s) => Ok(FullMsgId {
                    peer: self.key.peer,
                    message: s.get(index)?,
                }),
                Mode::Sorted { part, migrated } => {
                    let size = self.migrated_size(part, migrated)?;
                    if size != 0 && index < size {
                        Ok(FullMsgId {
                            peer: self.key.migrated,
                            message: migrated.as_ref().ok_or(DomainError)?.get(index)?,
                        })
                    } else {
                        let index = index.checked_sub(size).ok_or(DomainError)?;
                        Ok(FullMsgId {
                            peer: self.key.peer,
                            message: part.get(index)?,
                        })
                    }
                }
            }
        }
        pub fn distance(&self, a: &Key, b: &Key) -> Result<Option<i32>, DomainError> {
            let Some(i) = self.index_of(compute_id(a)?)? else {
                return Ok(None);
            };
            let Some(j) = self.index_of(compute_id(b)?)? else {
                return Ok(None);
            };
            Ok(Some(j.checked_sub(i).ok_or(DomainError)?))
        }
        pub fn nearest(&self, id: i64) -> Result<Option<FullMsgId>, DomainError> {
            let wrap = compute_id_for;
            match &self.mode {
                Mode::Unsorted(s) => Ok(if s.index_of(id).is_some() {
                    Some(wrap(self.key.peer, id))
                } else {
                    s.ids.get(s.ids.len() / 2).map(|&x| wrap(self.key.peer, x))
                }),
                Mode::Sorted { part, migrated } => {
                    if server(id) {
                        if let Some(x) = part.nearest(id) {
                            Ok(Some(wrap(self.key.peer, x)))
                        } else if self.isolated_part(part, migrated) {
                            Ok(None)
                        } else {
                            Ok(migrated
                                .as_ref()
                                .ok_or(DomainError)?
                                .nearest(SERVER_MAX - 1)
                                .map(|x| wrap(self.key.migrated, x)))
                        }
                    } else {
                        let found = if let Some(m) = migrated {
                            m.nearest(id.checked_add(SERVER_MAX).ok_or(DomainError)?)
                        } else {
                            None
                        };
                        if let Some(x) = found {
                            Ok(Some(wrap(self.key.migrated, x)))
                        } else if self.isolated_migrated(migrated)? {
                            Ok(None)
                        } else {
                            Ok(part.nearest(0).map(|x| wrap(self.key.peer, x)))
                        }
                    }
                }
            }
        }
    }
}
