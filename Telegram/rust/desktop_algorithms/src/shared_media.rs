/* Telegram Desktop Rust migration, GPL-3.0-or-later.
 * storage/storage_shared_media.{h,cpp}, e8b22f48c1ba4900473b6982842e97a05c58ce2b.
 * Original notices: https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL */
//! Frozen SharedMedia C ABI. Caller obligations are specified in tg_shared_media.h.
use self::algorithm::{
    self as core, Action, Command, Frame, Inputs, Key, ListOperation, Notification, Owner, Response,
};
use std::{
    mem::{align_of, size_of},
    panic::{catch_unwind, AssertUnwindSafe},
    ptr,
    sync::{
        atomic::{AtomicUsize, Ordering},
        Arc,
    },
};

const OK: u8 = 0;
const DOMAIN: u8 = 2;
const CAPACITY: u8 = 3;
const INVALID: u8 = 255;
#[repr(C)]
#[derive(Clone, Copy, Default, Debug, PartialEq, Eq)]
pub struct TgSharedMediaKey {
    pub peer: u64,
    pub topic: i64,
    pub monoforum: u64,
}
#[repr(C)]
#[derive(Clone, Copy, Default, Debug)]
pub struct TgSharedMediaInputs {
    pub key: TgSharedMediaKey,
    pub mask: u32,
    pub media_type: i32,
}
#[repr(C)]
#[derive(Clone, Copy, Default, Debug)]
pub struct TgSharedMediaRow {
    pub key: TgSharedMediaKey,
    pub bank: u64,
}
#[repr(C)]
#[derive(Clone, Copy, Default, Debug)]
pub struct TgSharedMediaInfo {
    pub banks: usize,
    pub reserved: [u8; 8],
}
#[repr(C)]
#[derive(Clone, Copy, Default, Debug)]
pub struct TgSharedMediaAction {
    pub key: TgSharedMediaKey,
    pub bank: u64,
    pub kind: u8,
    pub media_type: u8,
    pub operation: u8,
    pub event: u8,
    pub reserved: [u8; 12],
}
#[repr(C)]
#[derive(Clone, Copy, Default, Debug)]
pub struct TgSharedMediaResponse {
    pub inputs: TgSharedMediaInputs,
    pub kind: u8,
    pub reserved: [u8; 7],
}
pub struct TgSharedMedia {
    owner: Owner,
    lease: Arc<AtomicUsize>,
}
pub struct TgSharedMediaFrame {
    frame: Frame,
    lease: Arc<AtomicUsize>,
    failed: bool,
}
impl Drop for TgSharedMediaFrame {
    fn drop(&mut self) {
        self.lease.fetch_sub(1, Ordering::Relaxed);
    }
}
impl From<TgSharedMediaKey> for Key {
    fn from(k: TgSharedMediaKey) -> Self {
        Self {
            peer: k.peer,
            topic: k.topic,
            monoforum: k.monoforum,
        }
    }
}
impl From<Key> for TgSharedMediaKey {
    fn from(k: Key) -> Self {
        Self {
            peer: k.peer,
            topic: k.topic,
            monoforum: k.monoforum,
        }
    }
}
fn guarded<T>(f: impl FnOnce() -> T) -> T {
    catch_unwind(AssertUnwindSafe(f)).unwrap_or_else(|_| std::process::abort())
}
fn span<T>(p: *const T, n: usize, null_empty: bool) -> Option<(usize, usize)> {
    if p.is_null() {
        return if null_empty && n == 0 {
            Some((0, 0))
        } else {
            None
        };
    }
    let start = p as usize;
    if !start.is_multiple_of(align_of::<T>()) {
        return None;
    }
    let len = size_of::<T>().checked_mul(n)?;
    if len > isize::MAX as usize {
        return None;
    }
    Some((start, start.checked_add(len)?))
}
fn disjoint(spans: &[(usize, usize)]) -> bool {
    spans.iter().enumerate().all(|(i, a)| {
        spans[i + 1..]
            .iter()
            .all(|b| a.0 == a.1 || b.0 == b.1 || a.1 <= b.0 || b.1 <= a.0)
    })
}
fn valid(spans: &[Option<(usize, usize)>]) -> bool {
    spans.iter().all(Option::is_some)
        && disjoint(&spans.iter().flatten().copied().collect::<Vec<_>>())
}
fn command(c: u8) -> Option<Command> {
    Some(match c {
        0 => Command::AddNew,
        1 => Command::AddExisting,
        2 => Command::AddSlice,
        3 => Command::RemoveOne,
        4 => Command::RemoveAll,
        5 => Command::Invalidate,
        6 => Command::UnloadThread,
        7 => Command::UnloadAllTopics,
        _ => return None,
    })
}
fn wire(a: Action) -> TgSharedMediaAction {
    let mut w = TgSharedMediaAction::default();
    match a {
        Action::Complete => {}
        Action::QueryInputs => w.kind = 1,
        Action::CreateBank { key, bank } => {
            w.kind = 2;
            w.key = key.into();
            w.bank = bank.get()
        }
        Action::List {
            bank,
            media_type,
            operation,
        } => {
            w.kind = 3;
            w.bank = bank.get();
            w.media_type = media_type;
            w.operation = match operation {
                ListOperation::AddNew => 0,
                ListOperation::AddExisting => 1,
                ListOperation::AddSlice => 2,
                ListOperation::RemoveOne => 3,
                ListOperation::RemoveAll => 4,
                ListOperation::InvalidateBottom => 5,
            }
        }
        Action::DropBank { key, bank } => {
            w.kind = 4;
            w.key = key.into();
            w.bank = bank.get()
        }
        Action::Notify(event) => {
            w.kind = 5;
            w.event = match event {
                Notification::OneRemoved => 0,
                Notification::AllRemoved => 1,
                Notification::BottomInvalidated => 2,
            }
        }
    };
    w
}
fn new_owner(owner: Owner) -> *mut TgSharedMedia {
    Box::into_raw(Box::new(TgSharedMedia {
        owner,
        lease: Arc::new(AtomicUsize::new(0)),
    }))
}
/// Allocate an empty owner; panic or allocation failure aborts.
#[unsafe(no_mangle)]
pub extern "C" fn tg_shared_media_new() -> *mut TgSharedMedia {
    guarded(|| new_owner(Owner::new()))
}
/// # Safety
/// Null or a uniquely owned live handle; no live frames may remain.
#[unsafe(no_mangle)]
pub unsafe extern "C" fn tg_shared_media_free(p: *mut TgSharedMedia) {
    guarded(|| {
        if p.is_null() {
            return;
        }
        if span(p, 1, false).is_none() {
            std::process::abort()
        } // SAFETY: caller supplies the unique live allocation.
        unsafe {
            if (*p).lease.load(Ordering::Relaxed) != 0 {
                std::process::abort()
            }
            drop(Box::from_raw(p));
        }
    })
}
/// # Safety
/// The handle must be live and exclusively accessible as specified by the header.
#[unsafe(no_mangle)]
pub unsafe extern "C" fn tg_shared_media_take(p: *mut TgSharedMedia) -> *mut TgSharedMedia {
    guarded(|| {
        if span(p, 1, false).is_none() {
            return ptr::null_mut();
        } // SAFETY: shape checked; caller guarantees provenance and exclusivity.
        new_owner(unsafe { (&mut *p).owner.take_for_move() })
    })
}
/// # Safety
/// Both handles are live and exclusive. No frame call may run concurrently.
#[unsafe(no_mangle)]
pub unsafe extern "C" fn tg_shared_media_move_into(
    d: *mut TgSharedMedia,
    s: *mut TgSharedMedia,
) -> u8 {
    guarded(|| {
        let ds = span(d, 1, false);
        let ss = span(s, 1, false);
        if ds.is_none() || ss.is_none() {
            return INVALID;
        }
        if d == s {
            return OK;
        }
        if !valid(&[ds, ss]) {
            return INVALID;
        } // SAFETY: disjoint shapes checked; caller guarantees live exclusive allocations.
        unsafe {
            (*d).owner = (&mut *s).owner.take_for_move();
        }
        OK
    })
}
/// # Safety
/// All operands are live, properly allocated and disjoint, with writable output.
#[unsafe(no_mangle)]
pub unsafe extern "C" fn tg_shared_media_info(
    p: *const TgSharedMedia,
    out: *mut TgSharedMediaInfo,
) -> u8 {
    guarded(|| {
        if !valid(&[span(p, 1, false), span(out, 1, false)]) {
            return INVALID;
        } // SAFETY: validated shapes/disjointness; caller guarantees provenance.
        unsafe {
            let result = TgSharedMediaInfo {
                banks: (*p).owner.ordered().count(),
                reserved: [0; 8],
            };
            out.write(result);
        }
        OK
    })
}
/// # Safety
/// All operands are live, properly allocated and disjoint, with writable output.
#[unsafe(no_mangle)]
pub unsafe extern "C" fn tg_shared_media_lookup(
    p: *const TgSharedMedia,
    k: *const TgSharedMediaKey,
    t: i32,
    out: *mut u64,
) -> u8 {
    guarded(|| {
        if !valid(&[span(p, 1, false), span(k, 1, false), span(out, 1, false)]) {
            return INVALID;
        } // SAFETY: shapes/disjointness checked and caller guarantees provenance.
        unsafe {
            match (*p).owner.lookup_type((*k).into(), t) {
                Ok(v) => {
                    out.write(v.map_or(0, |b| b.get()));
                    OK
                }
                Err(_) => DOMAIN,
            }
        }
    })
}
/// # Safety
/// All spans are live, disjoint, and the full declared row capacity is writable.
#[unsafe(no_mangle)]
pub unsafe extern "C" fn tg_shared_media_copy_rows(
    p: *const TgSharedMedia,
    rows: *mut TgSharedMediaRow,
    capacity: usize,
    written: *mut usize,
) -> u8 {
    guarded(|| {
        if !valid(&[
            span(p, 1, false),
            span(rows, capacity, true),
            span(written, 1, false),
        ]) {
            return INVALID;
        } // SAFETY: complete spans checked; caller guarantees provenance and writable capacity.
        unsafe {
            let owner = &(*p).owner;
            let count = owner.ordered().count();
            if capacity < count {
                return CAPACITY;
            }
            for (i, (key, bank)) in owner.ordered().enumerate() {
                rows.add(i).write(TgSharedMediaRow {
                    key: key.into(),
                    bank: bank.get(),
                });
            }
            written.write(count);
        }
        OK
    })
}
/// # Safety
/// Owner is live and exclusively accessible; resulting frame must be freed once.
#[unsafe(no_mangle)]
pub unsafe extern "C" fn tg_shared_media_frame_new(
    p: *mut TgSharedMedia,
    c: u8,
) -> *mut TgSharedMediaFrame {
    guarded(|| {
        let Some(c) = command(c) else {
            return ptr::null_mut();
        };
        if span(p, 1, false).is_none() {
            return ptr::null_mut();
        } // SAFETY: caller guarantees a live exclusive owner.
        unsafe {
            let lease = Arc::clone(&(*p).lease);
            if lease.fetch_add(1, Ordering::Relaxed) == usize::MAX {
                std::process::abort()
            }
            Box::into_raw(Box::new(TgSharedMediaFrame {
                frame: Frame::new(c),
                lease,
                failed: false,
            }))
        }
    })
}
/// # Safety
/// Null or a live uniquely owned frame returned by frame_new, freed exactly once.
#[unsafe(no_mangle)]
pub unsafe extern "C" fn tg_shared_media_frame_free(p: *mut TgSharedMediaFrame) {
    guarded(|| {
        if p.is_null() {
            return;
        }
        if span(p, 1, false).is_none() {
            std::process::abort()
        } // SAFETY: caller transfers the live frame allocation exactly once.
        unsafe {
            drop(Box::from_raw(p));
        }
    })
}
/// # Safety
/// Handles and output are live, disjoint and exclusively accessible as applicable.
#[unsafe(no_mangle)]
pub unsafe extern "C" fn tg_shared_media_next(
    p: *mut TgSharedMedia,
    f: *mut TgSharedMediaFrame,
    out: *mut TgSharedMediaAction,
) -> u8 {
    guarded(|| {
        if !valid(&[span(p, 1, false), span(f, 1, false), span(out, 1, false)]) {
            return INVALID;
        } // SAFETY: disjoint shapes checked; caller guarantees live exclusive operands.
        unsafe {
            let owner = &mut *p;
            let frame = &mut *f;
            if !Arc::ptr_eq(&owner.lease, &frame.lease) {
                return INVALID;
            }
            if frame.failed {
                return DOMAIN;
            }
            match frame.frame.next(&mut owner.owner) {
                Ok(a) => {
                    out.write(wire(a));
                    OK
                }
                Err(_) => {
                    frame.failed = true;
                    DOMAIN
                }
            }
        }
    })
}
/// # Safety
/// Handles and response are live, disjoint and exclusively accessible as applicable.
#[unsafe(no_mangle)]
pub unsafe extern "C" fn tg_shared_media_resume(
    p: *mut TgSharedMedia,
    f: *mut TgSharedMediaFrame,
    r: *const TgSharedMediaResponse,
) -> u8 {
    guarded(|| {
        if !valid(&[span(p, 1, false), span(f, 1, false), span(r, 1, false)]) {
            return INVALID;
        } // SAFETY: disjoint shapes checked; caller guarantees live operands and exclusivity.
        unsafe {
            let owner = &mut *p;
            let frame = &mut *f;
            if !Arc::ptr_eq(&owner.lease, &frame.lease) {
                return INVALID;
            }
            if frame.failed {
                return DOMAIN;
            }
            let r = &*r;
            if r.reserved != [0; 7] {
                return INVALID;
            }
            let response = match r.kind {
                0 => Response::Unit,
                1 => Response::Inputs(Inputs {
                    key: r.inputs.key.into(),
                    mask: r.inputs.mask,
                    media_type: r.inputs.media_type,
                }),
                _ => return INVALID,
            };
            match frame.frame.resume(response) {
                Ok(()) => OK,
                Err(core::Error::WrongResponse) => INVALID,
                Err(_) => {
                    frame.failed = true;
                    DOMAIN
                }
            }
        }
    })
}

#[unsafe(no_mangle)]
pub extern "C" fn tg_shared_media_matches_document(
    media_type: i32,
    voice: u8,
    round: u8,
    audio: u8,
    gif: u8,
    video: u8,
    file: u8,
) -> u8 {
    match media_type {
        1 | 2 => video,
        3 => audio,
        4 => file,
        5 => voice,
        8 => u8::from(round != 0 || voice != 0),
        9 => gif,
        10 => round,
        _ => 0,
    }
}

mod algorithm {
    /* Telegram Desktop Rust migration, GPL-3.0-or-later.
     * storage/storage_shared_media.{h,cpp}, e8b22f48c1ba4900473b6982842e97a05c58ce2b.
     * Original notices: https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL */
    //! Safe control draft for pinned Telegram Desktop storage/storage_shared_media.
    //! This file is part of Telegram Desktop. License and copyright information:
    //! <https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL>.
    //! Native code retains payloads, list lifetimes, callbacks and streams.
    use std::{
        collections::BTreeMap,
        ops::Bound::{Excluded, Unbounded},
        sync::{
            atomic::{AtomicU64, Ordering},
            Arc,
        },
    };

    pub const TYPE_COUNT: u8 = 13;
    #[derive(Clone, Copy, Debug, Default, Eq, Ord, PartialEq, PartialOrd)]
    pub struct Key {
        pub peer: u64,
        pub topic: i64,
        pub monoforum: u64,
    }
    #[derive(Clone, Copy, Debug, Eq, PartialEq)]
    pub struct Bank(u64);
    impl Bank {
        pub fn get(self) -> u64 {
            self.0
        }
    }
    #[derive(Clone, Copy, Debug, Default, Eq, PartialEq)]
    pub struct Inputs {
        pub key: Key,
        pub mask: u32,
        pub media_type: i32,
    }
    #[derive(Clone, Copy, Debug, Eq, PartialEq)]
    pub enum Error {
        InvalidType,
        TokenExhausted,
        WrongResponse,
        InvalidatedTraversal,
    }
    pub fn validate_type(value: i32) -> Result<u8, Error> {
        if (0..i32::from(TYPE_COUNT)).contains(&value) {
            Ok(value as u8)
        } else {
            Err(Error::InvalidType)
        }
    }

    /// Tokens are unique within an owner and its move descendants. Independent
    /// owners require separate native token namespaces.
    #[derive(Debug)]
    pub struct Owner {
        rows: BTreeMap<Key, Bank>,
        next: Arc<AtomicU64>,
    }
    impl Default for Owner {
        fn default() -> Self {
            Self {
                rows: BTreeMap::new(),
                next: Arc::new(AtomicU64::new(1)),
            }
        }
    }
    impl Owner {
        pub fn new() -> Self {
            Self::default()
        }
        pub fn lookup(&self, key: Key) -> Option<Bank> {
            self.rows.get(&key).copied()
        }
        pub fn lookup_type(&self, key: Key, media_type: i32) -> Result<Option<Bank>, Error> {
            validate_type(media_type)?;
            Ok(self.lookup(key))
        }
        pub fn ordered(&self) -> impl Iterator<Item = (Key, Bank)> + '_ {
            self.rows.iter().map(|(&k, &b)| (k, b))
        }
        pub fn take_for_move(&mut self) -> Self {
            Self {
                rows: std::mem::take(&mut self.rows),
                next: Arc::clone(&self.next),
            }
        }
        fn enforce(&mut self, key: Key) -> Result<(Bank, bool), Error> {
            if let Some(bank) = self.lookup(key) {
                return Ok((bank, false));
            }
            // Zero marks exhaustion; MAX is allocated exactly once. Move descendants
            // share this sequence, including when their numeric owners use separate
            // threads. Native stream/thread safety remains a caller obligation.
            let value = self
                .next
                .fetch_update(Ordering::Relaxed, Ordering::Relaxed, |value| {
                    (value != 0).then_some(value.wrapping_add(1))
                })
                .map_err(|_| Error::TokenExhausted)?;
            let bank = Bank(value);
            self.rows.insert(key, bank);
            Ok((bank, true))
        }
        fn lower(&self, key: Key) -> Option<(Key, Bank)> {
            self.rows.range(key..).next().map(|(&k, &b)| (k, b))
        }
        fn after(&self, key: Key) -> Option<(Key, Bank)> {
            self.rows
                .range((Excluded(key), Unbounded))
                .next()
                .map(|(&k, &b)| (k, b))
        }
    }
    #[derive(Clone, Copy, Debug, Eq, PartialEq)]
    pub enum Command {
        AddNew,
        AddExisting,
        AddSlice,
        RemoveOne,
        RemoveAll,
        Invalidate,
        UnloadThread,
        UnloadAllTopics,
    }
    #[derive(Clone, Copy, Debug, Eq, PartialEq)]
    pub enum ListOperation {
        AddNew,
        AddExisting,
        AddSlice,
        RemoveOne,
        RemoveAll,
        InvalidateBottom,
    }
    #[derive(Clone, Copy, Debug, Eq, PartialEq)]
    pub enum Notification {
        OneRemoved,
        AllRemoved,
        BottomInvalidated,
    }
    #[derive(Clone, Copy, Debug, Eq, PartialEq)]
    pub enum Action {
        QueryInputs,
        CreateBank {
            key: Key,
            bank: Bank,
        },
        List {
            bank: Bank,
            media_type: u8,
            operation: ListOperation,
        },
        DropBank {
            key: Key,
            bank: Bank,
        },
        Notify(Notification),
        Complete,
    }
    #[derive(Clone, Copy, Debug, Eq, PartialEq)]
    pub enum Response {
        Inputs(Inputs),
        Unit,
    }
    #[derive(Clone, Copy, Debug)]
    enum State {
        Start,
        Route(u8),
        Types { bank: Bank, index: u8 },
        Slice { bank: Bank, media_type: u8 },
        Candidate(Option<(Key, Bank)>),
        Advance(Key, Bank),
        Finish,
        Done,
    }
    #[derive(Debug)]
    pub struct Frame {
        command: Command,
        state: State,
        pending: Option<Action>,
        inputs: Option<Inputs>,
        after_types: Option<State>,
    }
    impl Frame {
        pub fn new(command: Command) -> Self {
            Self {
                command,
                state: State::Start,
                pending: None,
                inputs: None,
                after_types: None,
            }
        }
        /// Repeats pending actions until correctly typed responses arrive.
        pub fn next(&mut self, owner: &mut Owner) -> Result<Action, Error> {
            if let Some(action) = self.pending {
                return Ok(action);
            }
            loop {
                let action = match self.state {
                    State::Start => {
                        let Some(i) = self.inputs.take() else {
                            return Ok(self.set(Action::QueryInputs));
                        };
                        match self.command {
                            Command::AddNew | Command::AddExisting | Command::AddSlice => {
                                let ty = if self.command == Command::AddSlice {
                                    Some(validate_type(i.media_type)?)
                                } else {
                                    None
                                };
                                let key = if self.command == Command::AddNew {
                                    Key {
                                        peer: i.key.peer,
                                        ..Key::default()
                                    }
                                } else {
                                    i.key
                                };
                                let (bank, created) = owner.enforce(key)?;
                                self.state = if let Some(media_type) = ty {
                                    State::Slice { bank, media_type }
                                } else {
                                    State::Types { bank, index: 0 }
                                };
                                self.after_types = Some(if self.command == Command::AddNew {
                                    State::Route(1)
                                } else {
                                    State::Done
                                });
                                if created {
                                    Some(Action::CreateBank { key, bank })
                                } else {
                                    None
                                }
                            }
                            Command::RemoveOne => {
                                self.inputs = Some(i);
                                self.state = State::Route(0);
                                None
                            }
                            Command::RemoveAll | Command::Invalidate | Command::UnloadAllTopics => {
                                let key = if self.command == Command::RemoveAll {
                                    i.key
                                } else {
                                    Key {
                                        peer: i.key.peer,
                                        ..Key::default()
                                    }
                                };
                                self.state = State::Candidate(owner.lower(key));
                                None
                            }
                            Command::UnloadThread => {
                                self.state = State::Done;
                                owner
                                    .rows
                                    .remove(&i.key)
                                    .map(|bank| Action::DropBank { key: i.key, bank })
                            }
                        }
                    }
                    State::Route(branch) => {
                        if branch == 3 {
                            self.state = State::Finish;
                            None
                        } else {
                            let Some(i) = self.inputs.take() else {
                                return Ok(self.set(Action::QueryInputs));
                            };
                            let key = match branch {
                                0 => Some(Key {
                                    peer: i.key.peer,
                                    ..Key::default()
                                }),
                                1 if i.key.topic != 0 => Some(Key {
                                    peer: i.key.peer,
                                    topic: i.key.topic,
                                    monoforum: 0,
                                }),
                                2 if i.key.monoforum != 0 => Some(Key {
                                    peer: i.key.peer,
                                    topic: 0,
                                    monoforum: i.key.monoforum,
                                }),
                                _ => None,
                            };
                            self.state = State::Route(branch + 1);
                            if let Some(bank) = key.and_then(|key| owner.lookup(key)) {
                                self.state = State::Types { bank, index: 0 };
                                self.after_types = Some(State::Route(branch + 1));
                            }
                            None
                        }
                    }
                    State::Types { bank, index } => {
                        if index == TYPE_COUNT {
                            self.state = self.after_types.take().expect("type continuation");
                            None
                        } else if self.command == Command::Invalidate {
                            self.state = State::Types {
                                bank,
                                index: index + 1,
                            };
                            Some(Action::List {
                                bank,
                                media_type: index,
                                operation: ListOperation::InvalidateBottom,
                            })
                        } else {
                            let Some(i) = self.inputs.take() else {
                                return Ok(self.set(Action::QueryInputs));
                            };
                            self.state = State::Types {
                                bank,
                                index: index + 1,
                            };
                            if i.mask & (1u32 << index) == 0 {
                                None
                            } else {
                                let operation = match self.command {
                                    Command::AddNew => ListOperation::AddNew,
                                    Command::AddExisting => ListOperation::AddExisting,
                                    Command::RemoveOne => ListOperation::RemoveOne,
                                    Command::RemoveAll => ListOperation::RemoveAll,
                                    _ => unreachable!(),
                                };
                                Some(Action::List {
                                    bank,
                                    media_type: index,
                                    operation,
                                })
                            }
                        }
                    }
                    State::Slice { bank, media_type } => {
                        self.state = State::Done;
                        Some(Action::List {
                            bank,
                            media_type,
                            operation: ListOperation::AddSlice,
                        })
                    }
                    State::Candidate(candidate) => {
                        let Some((key, bank)) = candidate else {
                            self.state = State::Finish;
                            continue;
                        };
                        let Some(i) = self.inputs.take() else {
                            return Ok(self.set(Action::QueryInputs));
                        };
                        let matches = key.peer == i.key.peer
                            && (self.command != Command::RemoveAll
                                || ((i.key.topic == 0 || key.topic == i.key.topic)
                                    && (i.key.monoforum == 0 || key.monoforum == i.key.monoforum)));
                        if !matches {
                            self.state = State::Finish;
                            None
                        } else if self.command == Command::UnloadAllTopics {
                            self.state = State::Candidate(owner.after(key));
                            if key.topic != 0 {
                                owner.rows.remove(&key);
                                Some(Action::DropBank { key, bank })
                            } else {
                                None
                            }
                        } else {
                            self.state = State::Types { bank, index: 0 };
                            self.after_types = Some(State::Advance(key, bank));
                            None
                        }
                    }
                    State::Advance(key, bank) => {
                        if owner.lookup(key) != Some(bank) {
                            return Err(Error::InvalidatedTraversal);
                        }
                        self.state = State::Candidate(owner.after(key));
                        None
                    }
                    State::Finish => {
                        self.state = State::Done;
                        match self.command {
                            Command::RemoveOne => Some(Action::Notify(Notification::OneRemoved)),
                            Command::RemoveAll => Some(Action::Notify(Notification::AllRemoved)),
                            Command::Invalidate => {
                                Some(Action::Notify(Notification::BottomInvalidated))
                            }
                            _ => None,
                        }
                    }
                    State::Done => return Ok(Action::Complete),
                };
                if let Some(action) = action {
                    return Ok(self.set(action));
                }
            }
        }
        fn set(&mut self, action: Action) -> Action {
            self.pending = Some(action);
            action
        }
        pub fn resume(&mut self, response: Response) -> Result<(), Error> {
            match (self.pending, response) {
                (Some(Action::QueryInputs), Response::Inputs(inputs)) => self.inputs = Some(inputs),
                (
                    Some(
                        Action::CreateBank { .. }
                        | Action::List { .. }
                        | Action::DropBank { .. }
                        | Action::Notify(_),
                    ),
                    Response::Unit,
                ) => {}
                _ => return Err(Error::WrongResponse),
            }
            self.pending = None;
            Ok(())
        }
    }
}
