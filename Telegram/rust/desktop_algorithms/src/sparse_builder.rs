//! C ABI for data/data_sparse_ids.{h,cpp}, SparseIdsSliceBuilder, e8b22f48.
//! GPL-3.0-or-later; original notices: https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
//! Shape checks cannot establish allocation liveness, provenance, or heap disjointness.
fn guarded<R>(operation: impl FnOnce() -> R) -> R {
    std::panic::catch_unwind(std::panic::AssertUnwindSafe(operation))
        .unwrap_or_else(|_| std::process::abort())
}
use self::algorithm::{Direction, Frame, Operation, Snapshot, SparseIdsSliceBuilder, Step};
use std::{
    mem::{align_of, size_of},
    ptr,
};

const OK: u8 = 0;
const NOT_FOUND: u8 = 1;
const DOMAIN: u8 = 2;
const CAPACITY: u8 = 3;
const ORDER: u8 = 4;
const INVALID: u8 = 255;
const COUNT: u32 = 1;
const BEFORE: u32 = 2;
const AFTER: u32 = 4;
const MESSAGES: u32 = 8;
pub struct TgSparseBuilder {
    builder: SparseIdsSliceBuilder,
    capture: Option<Snapshot>,
    frames: Vec<usize>,
}
pub struct TgSparseBuilderFrame {
    frame: Frame,
    owner: usize,
}
#[repr(C)]
#[derive(Clone, Copy)]
pub struct TgBuilderOperation {
    pub kind: u32,
    pub flags: u32,
    pub from: i64,
    pub till: i64,
    pub ids: *const i64,
    pub len: usize,
    pub count: i32,
    pub before: i32,
    pub after: i32,
    pub reserved: u32,
}
#[repr(C)]
#[derive(Clone, Copy, Debug, Default, PartialEq, Eq)]
pub struct TgBuilderStep {
    pub around: i64,
    pub kind: u32,
    pub direction: u8,
    pub result: u8,
    pub reserved: [u8; 2],
}
#[repr(C)]
#[derive(Clone, Copy, Debug, Default, PartialEq, Eq)]
pub struct TgBuilderSnapshot {
    pub len: u64,
    pub count: i32,
    pub before: i32,
    pub after: i32,
    pub flags: u32,
}
fn span<T>(p: *const T, n: usize, nullable: bool) -> Option<(usize, usize)> {
    let a = p as usize;
    if (a == 0 && (!nullable || n != 0)) || (a != 0 && !a.is_multiple_of(align_of::<T>())) {
        return None;
    }
    let bytes = n.checked_mul(size_of::<T>())?;
    if bytes > isize::MAX as usize {
        return None;
    }
    Some((a, a.checked_add(bytes)?))
}
fn overlap(a: (usize, usize), b: (usize, usize)) -> bool {
    a.0 < a.1 && b.0 < b.1 && a.0 < b.1 && b.0 < a.1
}
fn disjoint(spans: &[(usize, usize)]) -> bool {
    spans
        .iter()
        .enumerate()
        .all(|(i, a)| spans[i + 1..].iter().all(|b| !overlap(*a, *b)))
}
fn frame_disjoint(owner: &TgSparseBuilder, spans: &[(usize, usize)], except: usize) -> bool {
    owner.frames.iter().filter(|&&p| p != except).all(|&p| {
        let f = (p, p + size_of::<TgSparseBuilderFrame>());
        spans.iter().all(|s| !overlap(*s, f))
    })
}
fn opt(flag: u32, mask: u32, n: i32) -> Option<i32> {
    (flag & mask != 0).then_some(n)
}
#[unsafe(no_mangle)]
pub extern "C" fn tg_sparse_builder_new(key: i64, before: i32, after: i32) -> *mut TgSparseBuilder {
    guarded(|| {
        Box::into_raw(Box::new(TgSparseBuilder {
            builder: SparseIdsSliceBuilder::new(key, before, after),
            capture: None,
            frames: Vec::new(),
        }))
    })
}
/// # Safety
/// Null or an exclusively owned live owner from new, with no outstanding frames; consumed once. Calls must be serialized.
#[unsafe(no_mangle)]
pub unsafe extern "C" fn tg_sparse_builder_free(owner: *mut TgSparseBuilder) {
    if owner.is_null() {
        return;
    }
    guarded(|| {
        if span(owner, 1, false).is_none() {
            std::process::abort()
        } // SAFETY: caller guarantees the live exclusive owner.
        let o = unsafe { &*owner };
        if !o.frames.is_empty() {
            std::process::abort()
        } // SAFETY: ownership transfers exactly once.
        unsafe { drop(Box::from_raw(owner)) }
    })
}
/// # Safety
/// Pointers must satisfy the live, aligned, exclusive, disjoint allocation and heap requirements in tg_sparse_builder.h; calls are serialized. Shape checks do not validate liveness or heap aliases.
#[unsafe(no_mangle)]
pub unsafe extern "C" fn tg_sparse_builder_begin(
    owner: *mut TgSparseBuilder,
    operation: *const TgBuilderOperation,
    out: *mut *mut TgSparseBuilderFrame,
) -> u8 {
    guarded(|| {
        let (Some(h), Some(o), Some(d)) = (
            span(owner, 1, false),
            span(operation, 1, false),
            span(out, 1, false),
        ) else {
            return INVALID;
        };
        if !disjoint(&[h, o, d]) {
            return INVALID;
        }
        // SAFETY: operation shape and outer disjointness checked; caller guarantees readable live allocation.
        let op = unsafe { ptr::read(operation) };
        let allowed = match op.kind {
            0 => COUNT | BEFORE | AFTER,
            1 => COUNT | MESSAGES,
            2..=5 => 0,
            _ => return INVALID,
        };
        if op.flags & !allowed != 0 || op.reserved != 0 {
            return INVALID;
        }
        let used = op.kind == 0 || (op.kind == 1 && op.flags & MESSAGES != 0);
        if !used && (!op.ids.is_null() || op.len != 0) {
            return INVALID;
        }
        let ids = if used {
            let Some(s) = span(op.ids, op.len, true) else {
                return INVALID;
            };
            s
        } else {
            (0, 0)
        };
        if !disjoint(&[h, o, d, ids]) {
            return INVALID;
        }
        // SAFETY: owner shape checked; caller guarantees live serialized owner and disjoint heaps.
        let state = unsafe { &mut *owner };
        if !frame_disjoint(state, &[o, d, ids], 0) {
            return INVALID;
        }
        if used && op.len > i32::MAX as usize {
            return DOMAIN;
        }
        let values = if used && op.len > 0 {
            // SAFETY: checked shape and caller guarantees live readable input extent, disjoint from owner/heaps.
            unsafe { std::slice::from_raw_parts(op.ids, op.len) }.to_vec()
        } else {
            Vec::new()
        };
        let operation = match op.kind {
            0 => Operation::Initial(Snapshot {
                ids: values,
                full_count: opt(op.flags, COUNT, op.count),
                skipped_before: opt(op.flags, BEFORE, op.before),
                skipped_after: opt(op.flags, AFTER, op.after),
            }),
            1 => Operation::Update {
                from: op.from,
                till: op.till,
                messages: used.then_some(values),
                count: opt(op.flags, COUNT, op.count),
            },
            2 => Operation::RemoveOne(op.from),
            3 => Operation::RemoveAll,
            4 => Operation::InvalidateBottom,
            _ => Operation::CheckInsufficient,
        };
        let frame = match state.builder.begin(operation) {
            Ok(f) => f,
            Err(_) => return DOMAIN,
        };
        let frame = Box::into_raw(Box::new(TgSparseBuilderFrame {
            frame,
            owner: owner as usize,
        }));
        state.frames.push(frame as usize);
        // SAFETY: output shape and disjointness checked; caller guarantees writable allocation.
        unsafe { ptr::write(out, frame) };
        OK
    })
}
/// # Safety
/// Owner and frame must be live allocations from this ABI; outputs and all allocations satisfy the serialized, exclusive, disjoint contract in the header. Checks do not prove liveness or heap disjointness.
#[unsafe(no_mangle)]
pub unsafe extern "C" fn tg_sparse_builder_advance(
    owner: *mut TgSparseBuilder,
    frame: *mut TgSparseBuilderFrame,
    out: *mut TgBuilderStep,
) -> u8 {
    guarded(|| {
        let (Some(h), Some(f), Some(d)) = (
            span(owner, 1, false),
            span(frame, 1, false),
            span(out, 1, false),
        ) else {
            return INVALID;
        };
        if !disjoint(&[h, f, d]) {
            return INVALID;
        }
        // SAFETY: shape checked; caller guarantees live owner and exclusive access.
        let state = unsafe { &mut *owner };
        if !frame_disjoint(state, &[d], frame as usize) {
            return INVALID;
        }
        if state.frames.last().copied() != Some(frame as usize) {
            return ORDER;
        }
        // SAFETY: top address identifies a live frame, exclusively accessible under the contract.
        let frame = unsafe { &mut *frame };
        if frame.owner != owner as usize {
            return ORDER;
        }
        let step = match state.builder.advance(&mut frame.frame) {
            Ok(s) => s,
            Err(_) => return DOMAIN,
        };
        let value = match step {
            Step::Request(r) => TgBuilderStep {
                around: r.around_id,
                kind: 0,
                direction: match r.direction {
                    Direction::Around => 0,
                    Direction::Before => 1,
                    Direction::After => 2,
                },
                result: 0,
                reserved: [0; 2],
            },
            Step::Done(r) => TgBuilderStep {
                around: 0,
                kind: 1,
                direction: 0,
                result: match r {
                    None => 0,
                    Some(false) => 1,
                    Some(true) => 2,
                },
                reserved: [0; 2],
            },
        };
        // SAFETY: output shape and disjointness checked; caller guarantees writable storage.
        unsafe { ptr::write(out, value) };
        OK
    })
}
/// # Safety
/// Null frame is allowed; otherwise owner and frame are live ABI allocations, serialized and disjoint, and the top frame is consumed once.
#[unsafe(no_mangle)]
pub unsafe extern "C" fn tg_sparse_builder_frame_free(
    owner: *mut TgSparseBuilder,
    frame: *mut TgSparseBuilderFrame,
) -> u8 {
    if frame.is_null() {
        return OK;
    }
    guarded(|| {
        let (Some(h), Some(f)) = (span(owner, 1, false), span(frame, 1, false)) else {
            return INVALID;
        };
        if overlap(h, f) {
            return INVALID;
        } // SAFETY: live exclusive owner is caller's obligation.
        let state = unsafe { &mut *owner };
        if state.frames.last().copied() != Some(frame as usize) {
            return ORDER;
        } // SAFETY: top frame is live and exclusively owned by caller.
        if unsafe { (*frame).owner } != owner as usize {
            return ORDER;
        }
        state.frames.pop(); // SAFETY: frame was allocated by Box and is consumed once.
        unsafe { drop(Box::from_raw(frame)) };
        OK
    })
}
/// # Safety
/// Owner and output satisfy the live, serialized, exclusive and disjoint allocation and heap contract in the header.
#[unsafe(no_mangle)]
pub unsafe extern "C" fn tg_sparse_builder_snapshot_prepare(
    owner: *mut TgSparseBuilder,
    out: *mut TgBuilderSnapshot,
) -> u8 {
    guarded(|| {
        let (Some(h), Some(d)) = (span(owner, 1, false), span(out, 1, false)) else {
            return INVALID;
        };
        if overlap(h, d) {
            return INVALID;
        } // SAFETY: live exclusive owner is caller's obligation.
        let state = unsafe { &mut *owner };
        if !frame_disjoint(state, &[d], 0) {
            return INVALID;
        }
        let snapshot = state.builder.snapshot();
        let value = TgBuilderSnapshot {
            len: snapshot.ids.len() as u64,
            count: snapshot.full_count.unwrap_or(0),
            before: snapshot.skipped_before.unwrap_or(0),
            after: snapshot.skipped_after.unwrap_or(0),
            flags: (u32::from(snapshot.full_count.is_some()) * COUNT)
                | (u32::from(snapshot.skipped_before.is_some()) * BEFORE)
                | (u32::from(snapshot.skipped_after.is_some()) * AFTER),
        };
        state.capture = Some(snapshot); // SAFETY: output shape checked and writable by contract.
        unsafe { ptr::write(out, value) };
        OK
    })
}
/// # Safety
/// Owner and full capacity output satisfy the live, serialized, exclusive and disjoint allocation and heap contract in the header; null output is permitted only at zero capacity.
#[unsafe(no_mangle)]
pub unsafe extern "C" fn tg_sparse_builder_snapshot_copy_ids(
    owner: *const TgSparseBuilder,
    out: *mut i64,
    capacity: usize,
) -> u8 {
    guarded(|| {
        let (Some(h), Some(d)) = (span(owner, 1, false), span(out, capacity, true)) else {
            return INVALID;
        };
        if overlap(h, d) {
            return INVALID;
        } // SAFETY: caller guarantees live owner and serialized access.
        let state = unsafe { &*owner };
        if !frame_disjoint(state, &[d], 0) {
            return INVALID;
        }
        let Some(s) = &state.capture else {
            return NOT_FOUND;
        };
        if capacity < s.ids.len() {
            return CAPACITY;
        }
        if !s.ids.is_empty() {
            // SAFETY: full output capacity checked; caller guarantees writable disjoint storage.
            unsafe { ptr::copy_nonoverlapping(s.ids.as_ptr(), out, s.ids.len()) }
        }
        OK
    })
}

/// Transfer numeric state while retaining both stable owner/frame identities.
/// # Safety
/// Distinct live exclusive ABI owners and their heaps/frames must be disjoint;
/// serialize calls and follow tg_sparse_builder_lifecycle.h. No callback occurs.
#[unsafe(no_mangle)]
pub unsafe extern "C" fn tg_sparse_builder_move_into(
    dst: *mut TgSparseBuilder,
    src: *mut TgSparseBuilder,
) -> u8 {
    guarded(|| {
        let (Some(d), Some(s)) = (span(dst, 1, false), span(src, 1, false)) else {
            return INVALID;
        };
        if overlap(d, s) {
            return INVALID;
        }
        // SAFETY: outer owner shapes/disjointness checked; the caller guarantees
        // live distinct allocations, exclusive access and disjoint owned heaps.
        let (target, source) = unsafe { (&mut *dst, &mut *src) };
        if !frame_disjoint(target, &[s], 0) || !frame_disjoint(source, &[d], 0) {
            return INVALID;
        }
        target.builder.move_state_from(&mut source.builder);
        target.capture = None;
        source.capture = None;
        OK
    })
}

/// Classify a borrowed native input before it can be materialized.
/// # Safety
/// Owner and output obey the live, serialized, aligned and disjoint allocation
/// and heap contract in both sparse builder headers. Checks do not prove liveness.
#[unsafe(no_mangle)]
pub unsafe extern "C" fn tg_sparse_builder_update_needs_messages(
    owner: *const TgSparseBuilder,
    from: i64,
    till: i64,
    has_messages: u8,
    out: *mut u8,
) -> u8 {
    guarded(|| {
        let (Some(h), Some(d)) = (span(owner, 1, false), span(out, 1, false)) else {
            return INVALID;
        };
        if overlap(h, d) {
            return INVALID;
        }
        // SAFETY: checked owner shape; caller guarantees live serialized owner.
        let state = unsafe { &*owner };
        if !frame_disjoint(state, &[d], 0) {
            return INVALID;
        }
        let result = u8::from(
            state
                .builder
                .update_needs_messages(from, till, has_messages != 0),
        );
        // SAFETY: checked output shape/outer disjointness, writable and heap-
        // disjoint by caller contract. No callback or borrow escapes this call.
        unsafe { ptr::write(out, result) };
        OK
    })
}

mod algorithm {
    //! Safe state owner for Telegram Desktop `data/data_sparse_ids.{h,cpp}`,
    //! SparseIdsSliceBuilder, revision e8b22f48c1ba4900473b6982842e97a05c58ce2b.
    //! GPL-3.0-or-later. Original copyright and license: https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL

    pub const SERVER_MAX_MSG_ID: i64 = 1_i64 << 56;

    #[derive(Clone, Debug, Default, PartialEq, Eq)]
    pub struct Snapshot {
        pub ids: Vec<i64>,
        pub full_count: Option<i32>,
        pub skipped_before: Option<i32>,
        pub skipped_after: Option<i32>,
    }

    #[derive(Clone, Debug, PartialEq, Eq)]
    pub enum Operation {
        Initial(Snapshot),
        Update {
            from: i64,
            till: i64,
            messages: Option<Vec<i64>>,
            count: Option<i32>,
        },
        RemoveOne(i64),
        RemoveAll,
        InvalidateBottom,
        CheckInsufficient,
    }

    #[derive(Clone, Copy, Debug, PartialEq, Eq)]
    pub enum Direction {
        Before,
        After,
        Around,
    }
    #[derive(Clone, Copy, Debug, PartialEq, Eq)]
    pub struct Request {
        pub around_id: i64,
        pub direction: Direction,
    }
    #[derive(Clone, Copy, Debug, PartialEq, Eq)]
    pub enum Step {
        Request(Request),
        Done(Option<bool>),
    }
    /// Evaluated arithmetic, size, or iterator is outside the supported C++ domain.
    #[derive(Clone, Copy, Debug, PartialEq, Eq)]
    pub struct DomainError;

    #[derive(Clone, Copy, Debug, PartialEq, Eq)]
    enum Phase {
        Before,
        End,
        Count,
        Done,
    }
    /// Opaque continuation. The caller must bind it to its original live builder and
    /// resume suspended frames in stack order, after handling each request.
    #[derive(Clone, Debug, PartialEq, Eq)]
    pub struct Frame {
        phase: Phase,
        end: i64,
        requested: bool,
        result: Option<bool>,
    }

    #[derive(Clone, Debug, PartialEq, Eq)]
    pub struct SparseIdsSliceBuilder {
        key: i64,
        limit_before: i32,
        limit_after: i32,
        state: Snapshot,
    }

    fn bounded(value: i64) -> Result<i32, DomainError> {
        i32::try_from(value).map_err(|_| DomainError)
    }
    fn normalize(mut ids: Vec<i64>) -> Result<Vec<i64>, DomainError> {
        if ids.len() > i32::MAX as usize {
            return Err(DomainError);
        }
        ids.sort_unstable();
        ids.dedup();
        Ok(ids)
    }
    impl SparseIdsSliceBuilder {
        pub fn new(key: i64, limit_before: i32, limit_after: i32) -> Self {
            Self {
                key,
                limit_before,
                limit_after,
                state: Snapshot::default(),
            }
        }
        pub fn snapshot(&self) -> Snapshot {
            self.state.clone()
        }
        /// Original implicit native move: scalar configuration and optional counts
        /// are copied, ID storage transfers, and the source stays usable with no IDs.
        /// Suspended frames remain bound to their respective original owners.
        pub fn move_state_from(&mut self, source: &mut Self) {
            self.key = source.key;
            self.limit_before = source.limit_before;
            self.limit_after = source.limit_after;
            self.state = Snapshot {
                ids: std::mem::take(&mut source.state.ids),
                full_count: source.state.full_count,
                skipped_before: source.state.skipped_before,
                skipped_after: source.state.skipped_after,
            };
        }
        /// Classify before asking native code to materialize a borrowed message set.
        /// A nonintersecting update must not dereference its message pointer.
        pub fn update_needs_messages(&self, from: i64, till: i64, has_messages: bool) -> bool {
            let low = self.state.ids.first().copied().unwrap_or(self.key);
            let high = self.state.ids.last().copied().unwrap_or(self.key);
            has_messages && from <= high && low <= till
        }
        /// On failure neither owner nor continuation is changed. This bounded
        /// implementation clones the owner to preflight each operation stage.
        pub fn begin(&mut self, op: Operation) -> Result<Frame, DomainError> {
            let mut next = self.clone();
            let frame = next.begin_inner(op)?;
            *self = next;
            Ok(frame)
        }
        fn begin_inner(&mut self, op: Operation) -> Result<Frame, DomainError> {
            let result = match op {
                Operation::Initial(s) => {
                    self.merge(s.ids, s.full_count, s.skipped_before, s.skipped_after)?;
                    Some(true)
                }
                Operation::Update {
                    from,
                    till,
                    messages,
                    count,
                } => {
                    let intersects = self.update_needs_messages(from, till, messages.is_some());
                    if !intersects && count.is_none() {
                        return Ok(Self::done(Some(false)));
                    }
                    self.merge(
                        if intersects {
                            messages.unwrap_or_default()
                        } else {
                            Vec::new()
                        },
                        count,
                        (from == 0).then_some(0),
                        (till == SERVER_MAX_MSG_ID).then_some(0),
                    )?;
                    Some(true)
                }
                Operation::RemoveOne(id) => {
                    let mut changed = false;
                    if let Some(n) = (&mut self.state.full_count).as_mut().filter(|n| **n > 0) {
                        *n -= 1;
                        changed = true;
                    }
                    match self.state.ids.binary_search(&id) {
                        Ok(i) => {
                            self.state.ids.remove(i);
                            changed = true;
                        }
                        Err(_) => {
                            if let (Some(&first), Some(&last)) =
                                (self.state.ids.first(), self.state.ids.last())
                            {
                                let skip = if first > id {
                                    &mut self.state.skipped_before
                                } else if last < id {
                                    &mut self.state.skipped_after
                                } else {
                                    &mut None
                                };
                                if let Some(n) = (skip).as_mut().filter(|n| **n > 0) {
                                    *n -= 1;
                                    changed = true;
                                }
                            }
                        }
                    }
                    if !changed {
                        return Ok(Self::done(Some(false)));
                    }
                    Some(true)
                }
                Operation::RemoveAll => {
                    self.state = Snapshot {
                        ids: Vec::new(),
                        full_count: Some(0),
                        skipped_before: Some(0),
                        skipped_after: Some(0),
                    };
                    return Ok(Self::done(Some(true)));
                }
                Operation::InvalidateBottom => {
                    self.state.full_count = None;
                    self.state.skipped_after = None;
                    Some(true)
                }
                Operation::CheckInsufficient => None,
            };
            self.prepare(result)
        }
        fn done(result: Option<bool>) -> Frame {
            Frame {
                phase: Phase::Done,
                end: 0,
                requested: false,
                result,
            }
        }
        fn merge(
            &mut self,
            ids: Vec<i64>,
            count: Option<i32>,
            before: Option<i32>,
            after: Option<i32>,
        ) -> Result<(), DomainError> {
            let ids = normalize(ids)?;
            if ids.is_empty() {
                if count.is_some() && self.state.full_count != count {
                    self.state.full_count = count;
                    // MSVC x64 compares int to size_t after unsigned conversion.
                    if (count.unwrap_or_default() as u64) <= self.state.ids.len() as u64 {
                        self.state.full_count = Some(self.state.ids.len() as i32);
                        self.state.skipped_before = Some(0);
                        self.state.skipped_after = Some(0);
                    }
                }
            } else {
                if count.is_some() {
                    self.state.full_count = count;
                }
                let old_min = self.state.ids.first().copied().unwrap_or(-1);
                let old_max = self.state.ids.last().copied().unwrap_or(-1);
                let old_before = self.state.skipped_before;
                let old_after = self.state.skipped_after;
                let first = ids[0];
                let last = ids[ids.len() - 1];
                self.state.ids.extend(ids);
                self.state.ids = normalize(std::mem::take(&mut self.state.ids))?;
                let anchor_before = before.map(|n| (first, n)).or_else(|| {
                    (old_min >= 0)
                        .then_some(old_before.map(|n| (old_min, n)))
                        .flatten()
                });
                let anchor_after = after.map(|n| (last, n)).or_else(|| {
                    (old_max >= 0)
                        .then_some(old_after.map(|n| (old_max, n)))
                        .flatten()
                });
                self.state.skipped_before = match anchor_before {
                    Some((id, n)) => {
                        let i = self.state.ids.binary_search(&id).map_err(|_| DomainError)?;
                        Some(bounded(i64::from(n) - i as i64)?.max(0))
                    }
                    None => None,
                };
                self.state.skipped_after = match anchor_after {
                    Some((id, n)) => {
                        let i = self.state.ids.binary_search(&id).map_err(|_| DomainError)?;
                        Some(bounded(i64::from(n) - (self.state.ids.len() - i - 1) as i64)?.max(0))
                    }
                    None => None,
                };
            }
            if let Some(full) = self.state.full_count {
                let size = self.state.ids.len() as i64;
                if let (Some(before), None) = (self.state.skipped_before, self.state.skipped_after)
                {
                    let first = full.checked_sub(before).ok_or(DomainError)?;
                    self.state.skipped_after = Some(bounded(i64::from(first) - size)?);
                } else if let (None, Some(after)) =
                    (self.state.skipped_before, self.state.skipped_after)
                {
                    let first = full.checked_sub(after).ok_or(DomainError)?;
                    self.state.skipped_before = Some(bounded(i64::from(first) - size)?);
                }
            }
            Ok(())
        }
        fn prepare(&mut self, result: Option<bool>) -> Result<Frame, DomainError> {
            if self.key == 0 {
                return Ok(Frame {
                    phase: Phase::Count,
                    end: 0,
                    requested: false,
                    result,
                });
            }
            let p = self.state.ids.partition_point(|id| *id < self.key) as i64;
            let begin = p - i64::from(self.limit_before);
            let end = self.state.ids.len() as i64 - p - i64::from(self.limit_after) - 1;
            let mut frame = Frame {
                phase: Phase::Before,
                end,
                requested: false,
                result,
            };
            if begin > 0 {
                let n = usize::try_from(begin).map_err(|_| DomainError)?;
                if n > self.state.ids.len() {
                    return Err(DomainError);
                }
                if let Some(skip) = self.state.skipped_before {
                    self.state.skipped_before = Some(bounded(i64::from(skip) + begin)?);
                }
                self.state.ids.drain(..n);
                frame.phase = Phase::End;
            } else if begin == 0 || self.state.skipped_before.is_some_and(|n| n <= 0) {
                frame.phase = Phase::End;
            }
            Ok(frame)
        }
        /// Returns at most one callback request; no borrow survives this call.
        pub fn advance(&mut self, frame: &mut Frame) -> Result<Step, DomainError> {
            let mut owner = self.clone();
            let mut continuation = frame.clone();
            let step = owner.advance_inner(&mut continuation)?;
            *self = owner;
            *frame = continuation;
            Ok(step)
        }
        fn advance_inner(&mut self, frame: &mut Frame) -> Result<Step, DomainError> {
            loop {
                match frame.phase {
                    Phase::Before => {
                        frame.phase = Phase::End;
                        frame.requested = true;
                        return Ok(Step::Request(self.request(Direction::Before)));
                    }
                    Phase::End => {
                        frame.phase = Phase::Count;
                        if frame.end > 0 {
                            let n = usize::try_from(frame.end).map_err(|_| DomainError)?;
                            if n > self.state.ids.len() {
                                return Err(DomainError);
                            }
                            if let Some(skip) = self.state.skipped_after {
                                self.state.skipped_after =
                                    Some(bounded(i64::from(skip) + frame.end)?);
                            }
                            self.state.ids.truncate(self.state.ids.len() - n);
                        } else if frame.end < 0 && self.state.skipped_after.is_none_or(|n| n > 0) {
                            frame.requested = true;
                            return Ok(Step::Request(self.request(Direction::After)));
                        }
                    }
                    Phase::Count => {
                        frame.phase = Phase::Done;
                        if self.state.full_count.is_none() && !frame.requested {
                            return Ok(Step::Request(Request {
                                around_id: 0,
                                direction: Direction::Around,
                            }));
                        }
                    }
                    Phase::Done => return Ok(Step::Done(frame.result)),
                }
            }
        }
        fn request(&self, direction: Direction) -> Request {
            match direction {
                Direction::Before if !self.state.ids.is_empty() => Request {
                    around_id: self.state.ids[0],
                    direction,
                },
                Direction::After if !self.state.ids.is_empty() => Request {
                    around_id: self.state.ids[self.state.ids.len() - 1],
                    direction,
                },
                _ => Request {
                    around_id: self.key,
                    direction: Direction::Around,
                },
            }
        }
    }
}
