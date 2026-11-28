/* Telegram Desktop Rust migration, GPL-3.0-or-later. api/api_unread_things.cpp,
 * pinned e8b22f48. Original notices: https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL */
//! C continuation ABI; caller owns all native identities and serializes calls.
use policy::{self as core, Action, Command, Frame, Kind, Owner, PeerFacts, Response};
use std::{
    mem::{align_of, size_of},
    num::NonZeroU64,
    ptr,
    sync::{
        atomic::{AtomicUsize, Ordering},
        Arc,
    },
};

pub struct TgApiUnread {
    owner: Owner,
    lease: Arc<AtomicUsize>,
}
pub struct TgApiUnreadFrame {
    frame: Frame,
    lease: Arc<AtomicUsize>,
}
#[repr(C)]
#[derive(Clone, Copy, Default, Debug, PartialEq, Eq)]
pub struct TgApiUnreadCommand {
    pub thread: u64,
    pub message_id: i64,
    pub loaded: i32,
    pub command: u8,
    pub kind: u8,
    pub success: u8,
    pub reserved: [u8; 9],
}
#[repr(C)]
#[derive(Clone, Copy, Default, Debug, PartialEq, Eq)]
pub struct TgApiUnreadAction {
    pub value: i64,
    pub offset: i64,
    pub loaded: i32,
    pub limit: i32,
    pub add_offset: i32,
    pub action: u8,
    pub kind: u8,
    pub reserved: [u8; 10],
}
#[repr(C)]
#[derive(Clone, Copy, Default, Debug, PartialEq, Eq)]
pub struct TgApiUnreadResponse {
    pub value: i64,
    pub count: i32,
    pub loaded: i32,
    pub response: u8,
    pub flag: u8,
    pub peer_bits: u8,
    pub reserved: [u8; 13],
}
#[repr(C)]
#[derive(Clone, Copy, Default, Debug, PartialEq, Eq)]
pub struct TgApiUnreadRow {
    pub thread: u64,
    pub request_id: i32,
    pub kind: u8,
    pub reserved: [u8; 3],
}
#[repr(C)]
#[derive(Clone, Copy, Default, Debug, PartialEq, Eq)]
pub struct TgApiUnreadInfo {
    pub counts: [u64; 3],
    pub reserved: [u8; 8],
}
const INVALID: u8 = 255;
fn guarded<T>(f: impl FnOnce() -> T) -> T {
    std::panic::catch_unwind(std::panic::AssertUnwindSafe(f))
        .unwrap_or_else(|_| std::process::abort())
}
// These checks establish shape, not provenance or allocation validity; those are caller obligations.
fn span<T>(p: *const T, n: usize, null_empty: bool) -> Option<(usize, usize)> {
    let a = p as usize;
    if p.is_null() {
        return if n == 0 && null_empty {
            Some((0, 0))
        } else {
            None
        };
    }
    if !a.is_multiple_of(align_of::<T>()) {
        return None;
    }
    let bytes = size_of::<T>().checked_mul(n)?;
    if bytes > isize::MAX as usize {
        return None;
    }
    Some((a, a.checked_add(bytes)?))
}
fn valid(spans: &[Option<(usize, usize)>]) -> bool {
    let mut v = Vec::new();
    for s in spans {
        let Some((a, b)) = *s else { return false };
        if a != b {
            for &(c, d) in &v {
                if a < d && c < b {
                    return false;
                }
            }
            v.push((a, b));
        }
    }
    true
}
fn kind(v: u8) -> Option<Kind> {
    match v {
        0 => Some(Kind::Mentions),
        1 => Some(Kind::Reactions),
        2 => Some(Kind::PollVotes),
        _ => None,
    }
}
fn kind_wire(k: Kind) -> u8 {
    match k {
        Kind::Mentions => 0,
        Kind::Reactions => 1,
        Kind::PollVotes => 2,
    }
}
fn facts(b: u8) -> Option<PeerFacts> {
    if b & !31 != 0 {
        return None;
    }
    Some(PeerFacts {
        exists: b & 1 != 0,
        user: b & 2 != 0,
        chat: b & 4 != 0,
        megagroup: b & 8 != 0,
        monoforum: b & 16 != 0,
    })
}
fn boolean(b: u8) -> Option<bool> {
    match b {
        0 => Some(false),
        1 => Some(true),
        _ => None,
    }
}
fn command(c: TgApiUnreadCommand) -> Option<Command> {
    if c.reserved != [0; 9] {
        return None;
    }
    Some(match c.command {
        0 => Command::PreloadAll(NonZeroU64::new(c.thread)?),
        1 => Command::PreloadKind(NonZeroU64::new(c.thread)?, kind(c.kind)?),
        2 => Command::Request(NonZeroU64::new(c.thread)?, kind(c.kind)?, c.loaded),
        3 => Command::Completion(
            NonZeroU64::new(c.thread)?,
            kind(c.kind)?,
            c.loaded,
            boolean(c.success)?,
        ),
        4 => Command::Cancel(NonZeroU64::new(c.thread)?),
        5 => Command::MediaRead,
        6 => Command::MediaCompletion(c.message_id),
        _ => return None,
    })
}
fn response(r: TgApiUnreadResponse) -> Option<Response> {
    if r.reserved != [0; 13] {
        return None;
    }
    Some(match r.response {
        0 => Response::Peer(facts(r.peer_bits)?),
        1 => Response::Counts {
            count: r.count,
            loaded: r.loaded,
        },
        2 => Response::Sublist(boolean(r.flag)?),
        3 => Response::MaxLoaded(r.value),
        4 => Response::Sent(i32::try_from(r.value).ok()?),
        5 => Response::Unit,
        6 => Response::MediaId(if boolean(r.flag)? {
            Some(r.value)
        } else {
            None
        }),
        7 => Response::Found(boolean(r.flag)?),
        8 => Response::MentionsMe(boolean(r.flag)?),
        _ => return None,
    })
}
fn action(a: Option<Action>) -> TgApiUnreadAction {
    let mut o = TgApiUnreadAction::default();
    match a {
        None => {}
        Some(Action::ReadPeer(k)) => {
            o.action = 1;
            o.kind = kind_wire(k)
        }
        Some(Action::ReadCounts(k)) => {
            o.action = 2;
            o.kind = kind_wire(k)
        }
        Some(Action::ReadSublist) => o.action = 3,
        Some(Action::ReadMaxLoaded(k)) => {
            o.action = 4;
            o.kind = kind_wire(k)
        }
        Some(Action::Send {
            kind,
            loaded,
            offset,
            limit,
            add_offset,
        }) => {
            o.action = 5;
            o.kind = kind_wire(kind);
            o.loaded = loaded;
            o.offset = offset;
            o.limit = limit;
            o.add_offset = add_offset
        }
        Some(Action::ApplySlice { kind, loaded }) => {
            o.action = 6;
            o.kind = kind_wire(kind);
            o.loaded = loaded
        }
        Some(Action::CancelRequest(id)) => {
            o.action = 7;
            o.value = i64::from(id)
        }
        Some(Action::NextMediaId) => o.action = 8,
        Some(Action::RequestMessageData(id)) => {
            o.action = 9;
            o.value = id
        }
        Some(Action::LookupMessage(id)) => {
            o.action = 10;
            o.value = id
        }
        Some(Action::ReadMentionsMe) => o.action = 11,
        Some(Action::MarkMediaAndMentionRead) => o.action = 12,
    };
    o
}
fn boxed(owner: Owner) -> *mut TgApiUnread {
    Box::into_raw(Box::new(TgApiUnread {
        owner,
        lease: Arc::new(AtomicUsize::new(0)),
    }))
}
#[unsafe(no_mangle)]
pub extern "C" fn tg_api_unread_new() -> *mut TgApiUnread {
    guarded(|| boxed(Owner::default()))
}
/// # Safety
/// Handles and buffers must meet the lifetime, provenance, access and serialization requirements in tg_api_unread.h.
#[unsafe(no_mangle)]
pub unsafe extern "C" fn tg_api_unread_free(p: *mut TgApiUnread) {
    guarded(|| {
        if p.is_null() {
            return;
        }
        if !valid(&[span(p, 1, false)]) {
            std::process::abort()
        } // SAFETY: caller supplies a uniquely owned live handle.
        unsafe {
            if (*p).lease.load(Ordering::SeqCst) != 0 {
                std::process::abort()
            }
            drop(Box::from_raw(p))
        }
    })
}
/// # Safety
/// The handle must be live and serialized as specified in the header.
#[unsafe(no_mangle)]
pub unsafe extern "C" fn tg_api_unread_clone(p: *const TgApiUnread) -> *mut TgApiUnread {
    guarded(|| {
        if !valid(&[span(p, 1, false)]) {
            return ptr::null_mut();
        } // SAFETY: validated shape; caller guarantees live shared access.
        unsafe { boxed((*p).owner.clone()) }
    })
}
/// # Safety
/// The handle must be live and exclusively accessible as specified in the header.
#[unsafe(no_mangle)]
pub unsafe extern "C" fn tg_api_unread_take(p: *mut TgApiUnread) -> *mut TgApiUnread {
    guarded(|| {
        if !valid(&[span(p, 1, false)]) {
            return ptr::null_mut();
        } // SAFETY: validated shape; caller guarantees exclusive live access.
        unsafe { boxed((*p).owner.take_for_move()) }
    })
}
/// # Safety
/// All pointers must satisfy the header's live, disjoint and access requirements.
#[unsafe(no_mangle)]
pub unsafe extern "C" fn tg_api_unread_info(
    p: *const TgApiUnread,
    out: *mut TgApiUnreadInfo,
) -> u8 {
    guarded(|| {
        if !valid(&[span(p, 1, false), span(out, 1, false)]) {
            return INVALID;
        } // SAFETY: spans are disjoint and caller guarantees validity.
        unsafe {
            let mut v = TgApiUnreadInfo::default();
            for k in 0..3 {
                v.counts[k as usize] = (*p).owner.snapshot(kind(k).unwrap()).len() as u64
            }
            out.write(v)
        }
        0
    })
}
/// # Safety
/// All pointers must satisfy the header's live, disjoint and access requirements.
#[unsafe(no_mangle)]
pub unsafe extern "C" fn tg_api_unread_lookup(
    p: *const TgApiUnread,
    t: u64,
    k: u8,
    id: *mut i32,
    present: *mut u8,
) -> u8 {
    guarded(|| {
        if !valid(&[
            span(p, 1, false),
            span(id, 1, false),
            span(present, 1, false),
        ]) {
            return INVALID;
        }
        let (Some(t), Some(k)) = (NonZeroU64::new(t), kind(k)) else {
            return 2;
        }; // SAFETY: disjoint spans and live access are caller-guaranteed.
        unsafe {
            let v = (*p).owner.get(k, t);
            id.write(v.unwrap_or(0));
            present.write(u8::from(v.is_some()))
        }
        0
    })
}
/// # Safety
/// Rows cover capacity elements and all pointers satisfy the header's disjoint live access requirements.
#[unsafe(no_mangle)]
pub unsafe extern "C" fn tg_api_unread_copy_rows(
    p: *const TgApiUnread,
    rows: *mut TgApiUnreadRow,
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
        }
        let mut v = Vec::new(); // SAFETY: owner is live and readable by caller contract.
        unsafe {
            for k in 0..3 {
                for (t, id) in (*p).owner.snapshot(kind(k).unwrap()) {
                    v.push(TgApiUnreadRow {
                        thread: t.get(),
                        request_id: id,
                        kind: k,
                        reserved: [0; 3],
                    })
                }
            }
        }
        if capacity < v.len() {
            return 3;
        } // SAFETY: full output spans were checked and caller guarantees writable storage; nonoverlapping vector is Rust-owned.
        unsafe {
            if !v.is_empty() {
                ptr::copy_nonoverlapping(v.as_ptr(), rows, v.len())
            }
            written.write(v.len())
        }
        0
    })
}
/// # Safety
/// Owner and command must be live, disjoint and accessible as specified in the header.
#[unsafe(no_mangle)]
pub unsafe extern "C" fn tg_api_unread_frame_new(
    p: *mut TgApiUnread,
    c: *const TgApiUnreadCommand,
) -> *mut TgApiUnreadFrame {
    guarded(|| {
        if !valid(&[span(p, 1, false), span(c, 1, false)]) {
            return ptr::null_mut();
        } // SAFETY: caller guarantees initialized command and live owner.
        unsafe {
            let Some(c) = command(c.read()) else {
                return ptr::null_mut();
            };
            let lease = Arc::clone(&(*p).lease);
            lease.fetch_add(1, Ordering::SeqCst);
            Box::into_raw(Box::new(TgApiUnreadFrame {
                frame: Frame::new(c),
                lease,
            }))
        }
    })
}
/// # Safety
/// Frame must be null or a live allocation returned by frame_new, freed exactly once.
#[unsafe(no_mangle)]
pub unsafe extern "C" fn tg_api_unread_frame_free(p: *mut TgApiUnreadFrame) {
    guarded(|| {
        if p.is_null() {
            return;
        }
        if !valid(&[span(p, 1, false)]) {
            std::process::abort()
        } // SAFETY: caller provides an exclusively owned live frame.
        unsafe {
            let f = Box::from_raw(p);
            f.lease.fetch_sub(1, Ordering::SeqCst);
            drop(f)
        }
    })
}
/// # Safety
/// All pointers must satisfy the header's live, disjoint, exclusive and serialized access requirements.
#[unsafe(no_mangle)]
pub unsafe extern "C" fn tg_api_unread_next(
    p: *mut TgApiUnread,
    f: *mut TgApiUnreadFrame,
    out: *mut TgApiUnreadAction,
) -> u8 {
    guarded(|| {
        if !valid(&[span(p, 1, false), span(f, 1, false), span(out, 1, false)]) {
            return INVALID;
        } // SAFETY: checked disjoint shapes; caller guarantees live exclusive access.
        unsafe {
            if !Arc::ptr_eq(&(*p).lease, &(*f).lease) {
                return INVALID;
            }
            out.write(action((*f).frame.next(&mut (*p).owner)))
        }
        0
    })
}
/// # Safety
/// All pointers must satisfy the header's live, disjoint, exclusive and serialized access requirements.
#[unsafe(no_mangle)]
pub unsafe extern "C" fn tg_api_unread_resume(
    p: *mut TgApiUnread,
    f: *mut TgApiUnreadFrame,
    r: *const TgApiUnreadResponse,
) -> u8 {
    guarded(|| {
        if !valid(&[span(p, 1, false), span(f, 1, false), span(r, 1, false)]) {
            return INVALID;
        } // SAFETY: checked disjoint shapes; caller guarantees initialized response and live exclusive handles.
        unsafe {
            let Some(r) = response(r.read()) else {
                return INVALID;
            };
            if !Arc::ptr_eq(&(*p).lease, &(*f).lease) {
                return INVALID;
            }
            if (*f).frame.resume(r).is_err() {
                return INVALID;
            }
        }
        0
    })
}
/// # Safety
/// Output must be a live writable byte as specified in the header.
#[unsafe(no_mangle)]
pub unsafe extern "C" fn tg_api_unread_tracks(k: u8, b: u8, out: *mut u8) -> u8 {
    guarded(|| {
        if !valid(&[span(out, 1, false)]) {
            return INVALID;
        }
        let Some(p) = facts(b) else { return INVALID };
        let Some(k) = kind(k) else { return 2 };
        // SAFETY: caller guarantees writable output.
        unsafe { out.write(u8::from(core::tracks(k, p))) }
        0
    })
}

mod policy {
    /*
    This file is part of Telegram Desktop,
    the official desktop application for the Telegram messaging service.

    For license and copyright information please follow this link:
    https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
    */
    //! Safe staged draft of `api/api_unread_things.cpp` at e8b22f48.
    //! Native effects and borrowed object lifetimes remain with the caller.
    use std::collections::BTreeMap;
    use std::num::NonZeroU64;

    pub type Thread = NonZeroU64;
    #[derive(Clone, Copy, Debug, PartialEq, Eq, PartialOrd, Ord)]
    pub enum Kind {
        Mentions,
        Reactions,
        PollVotes,
    }
    const KINDS: [Kind; 3] = [Kind::Mentions, Kind::Reactions, Kind::PollVotes];
    #[derive(Clone, Copy, Debug, Default, PartialEq, Eq)]
    pub struct PeerFacts {
        pub exists: bool,
        pub user: bool,
        pub chat: bool,
        pub megagroup: bool,
        pub monoforum: bool,
    }
    pub fn tracks(kind: Kind, peer: PeerFacts) -> bool {
        peer.exists
            && match kind {
                Kind::Reactions => peer.user || peer.chat || peer.megagroup,
                Kind::Mentions | Kind::PollVotes => {
                    (peer.chat || peer.megagroup) && !peer.monoforum
                }
            }
    }
    #[derive(Clone, Debug, Default, PartialEq, Eq)]
    pub struct Owner {
        mentions: BTreeMap<Thread, i32>,
        reactions: BTreeMap<Thread, i32>,
        polls: BTreeMap<Thread, i32>,
    }
    impl Owner {
        fn map(&self, k: Kind) -> &BTreeMap<Thread, i32> {
            match k {
                Kind::Mentions => &self.mentions,
                Kind::Reactions => &self.reactions,
                Kind::PollVotes => &self.polls,
            }
        }
        fn map_mut(&mut self, k: Kind) -> &mut BTreeMap<Thread, i32> {
            match k {
                Kind::Mentions => &mut self.mentions,
                Kind::Reactions => &mut self.reactions,
                Kind::PollVotes => &mut self.polls,
            }
        }
        pub fn get(&self, k: Kind, thread: Thread) -> Option<i32> {
            self.map(k).get(&thread).copied()
        }
        pub fn snapshot(&self, k: Kind) -> Vec<(Thread, i32)> {
            self.map(k).iter().map(|(&t, &id)| (t, id)).collect()
        }
        pub fn take_for_move(&mut self) -> Self {
            std::mem::take(self)
        }
    }
    #[derive(Clone, Copy, Debug, PartialEq, Eq)]
    pub enum Command {
        PreloadAll(Thread),
        PreloadKind(Thread, Kind),
        Request(Thread, Kind, i32),
        Completion(Thread, Kind, i32, bool),
        Cancel(Thread),
        MediaRead,
        MediaCompletion(i64),
    }
    #[derive(Clone, Copy, Debug, PartialEq, Eq)]
    pub enum Action {
        ReadPeer(Kind),
        ReadCounts(Kind),
        ReadSublist,
        ReadMaxLoaded(Kind),
        Send {
            kind: Kind,
            loaded: i32,
            offset: i64,
            limit: i32,
            add_offset: i32,
        },
        ApplySlice {
            kind: Kind,
            loaded: i32,
        },
        CancelRequest(i32),
        NextMediaId,
        RequestMessageData(i64),
        LookupMessage(i64),
        ReadMentionsMe,
        MarkMediaAndMentionRead,
    }
    #[derive(Clone, Copy, Debug, PartialEq, Eq)]
    pub enum Response {
        Peer(PeerFacts),
        Counts { count: i32, loaded: i32 },
        Sublist(bool),
        MaxLoaded(i64),
        Sent(i32),
        Unit,
        MediaId(Option<i64>),
        Found(bool),
        MentionsMe(bool),
    }
    #[derive(Clone, Copy, Debug, PartialEq, Eq)]
    pub struct UnexpectedResponse;
    #[derive(Clone, Copy, Debug)]
    enum Phase {
        Start,
        Peer,
        Counts,
        Request,
        Sublist,
        Max,
        Send(i64),
        Insert(i32),
        Apply,
        Cancel,
        MediaNext,
        MediaRequest(i64),
        Lookup(i64),
        Mention,
        Mark,
        Done,
    }
    #[derive(Clone, Debug)]
    pub struct Frame {
        thread: Option<Thread>,
        kind: Kind,
        loaded: i32,
        all: bool,
        index: usize,
        phase: Phase,
        pending: Option<Action>,
        success: bool,
    }
    impl Frame {
        pub fn new(command: Command) -> Self {
            let mut f = Self {
                thread: None,
                kind: Kind::Mentions,
                loaded: 0,
                all: false,
                index: 0,
                phase: Phase::Start,
                pending: None,
                success: false,
            };
            match command {
                Command::PreloadAll(t) => {
                    f.thread = Some(t);
                    f.all = true;
                    f.phase = Phase::Peer;
                }
                Command::PreloadKind(t, k) => {
                    f.thread = Some(t);
                    f.kind = k;
                    f.phase = Phase::Counts;
                }
                Command::Request(t, k, l) => {
                    f.thread = Some(t);
                    f.kind = k;
                    f.loaded = l;
                    f.phase = Phase::Request;
                }
                Command::Completion(t, k, l, s) => {
                    f.thread = Some(t);
                    f.kind = k;
                    f.loaded = l;
                    f.success = s;
                }
                Command::Cancel(t) => {
                    f.thread = Some(t);
                    f.phase = Phase::Cancel;
                }
                Command::MediaRead => f.phase = Phase::MediaNext,
                Command::MediaCompletion(id) => f.phase = Phase::Lookup(id),
            }
            f
        }
        fn finish_kind(&mut self) {
            if self.all {
                self.index += 1;
                if self.index < KINDS.len() {
                    self.kind = KINDS[self.index];
                    self.phase = Phase::Peer;
                } else {
                    self.phase = Phase::Done;
                }
            } else {
                self.phase = Phase::Done;
            }
        }
        fn after_sublist(&mut self) {
            self.phase = if self.kind == Kind::Mentions || self.loaded != 0 {
                Phase::Max
            } else {
                Phase::Send(1)
            };
        }
        /// Returns the same pending action until an appropriate response is supplied.
        pub fn next(&mut self, owner: &mut Owner) -> Option<Action> {
            if self.pending.is_some() {
                return self.pending;
            }
            loop {
                let action = match self.phase {
                    Phase::Start => {
                        owner
                            .map_mut(self.kind)
                            .remove(&self.thread.expect("thread"));
                        if self.success {
                            self.phase = Phase::Apply;
                        } else {
                            self.phase = Phase::Done;
                        }
                        continue;
                    }
                    Phase::Peer => Action::ReadPeer(self.kind),
                    Phase::Counts => Action::ReadCounts(self.kind),
                    Phase::Request => {
                        if owner.get(self.kind, self.thread.expect("thread")).is_some() {
                            self.finish_kind();
                        } else if self.kind == Kind::Reactions {
                            self.after_sublist();
                        } else {
                            self.phase = Phase::Sublist;
                        }
                        continue;
                    }
                    Phase::Sublist => Action::ReadSublist,
                    Phase::Max => Action::ReadMaxLoaded(self.kind),
                    Phase::Send(offset) => {
                        let limit = if self.loaded != 0 { 100 } else { 10 };
                        Action::Send {
                            kind: self.kind,
                            loaded: self.loaded,
                            offset,
                            limit,
                            add_offset: if self.loaded != 0 { -101 } else { -10 },
                        }
                    }
                    Phase::Insert(id) => {
                        owner
                            .map_mut(self.kind)
                            .entry(self.thread.expect("thread"))
                            .or_insert(id);
                        self.finish_kind();
                        continue;
                    }
                    Phase::Apply => Action::ApplySlice {
                        kind: self.kind,
                        loaded: self.loaded,
                    },
                    Phase::Cancel => {
                        if self.index == KINDS.len() {
                            self.phase = Phase::Done;
                            continue;
                        }
                        let kind = KINDS[self.index];
                        self.index += 1;
                        if let Some(id) = owner.map_mut(kind).remove(&self.thread.expect("thread"))
                        {
                            Action::CancelRequest(id)
                        } else {
                            continue;
                        }
                    }
                    Phase::MediaNext => Action::NextMediaId,
                    Phase::MediaRequest(id) => Action::RequestMessageData(id),
                    Phase::Lookup(id) => Action::LookupMessage(id),
                    Phase::Mention => Action::ReadMentionsMe,
                    Phase::Mark => Action::MarkMediaAndMentionRead,
                    Phase::Done => return None,
                };
                self.pending = Some(action);
                return Some(action);
            }
        }
        /// Rejects a mismatched response without changing the frame or owner.
        pub fn resume(&mut self, response: Response) -> Result<(), UnexpectedResponse> {
            let next = match (self.pending, response) {
                (Some(Action::ReadPeer(k)), Response::Peer(p)) => {
                    if tracks(k, p) {
                        Phase::Counts
                    } else {
                        self.pending = None;
                        self.finish_kind();
                        return Ok(());
                    }
                }
                (Some(Action::ReadCounts(_)), Response::Counts { count, loaded }) => {
                    if count >= 0 && loaded < 5 && loaded < count {
                        self.loaded = loaded;
                        Phase::Request
                    } else {
                        self.pending = None;
                        self.finish_kind();
                        return Ok(());
                    }
                }
                (Some(Action::ReadSublist), Response::Sublist(b)) => {
                    if b {
                        self.pending = None;
                        self.finish_kind();
                        return Ok(());
                    } else if self.kind == Kind::Mentions || self.loaded != 0 {
                        Phase::Max
                    } else {
                        Phase::Send(1)
                    }
                }
                (Some(Action::ReadMaxLoaded(_)), Response::MaxLoaded(max)) => {
                    Phase::Send(max.max(1))
                }
                (Some(Action::Send { .. }), Response::Sent(id)) => Phase::Insert(id),
                (Some(Action::ApplySlice { .. }), Response::Unit) => Phase::Done,
                (Some(Action::CancelRequest(_)), Response::Unit) => Phase::Cancel,
                (Some(Action::NextMediaId), Response::MediaId(id)) => {
                    id.map_or(Phase::Done, Phase::MediaRequest)
                }
                (Some(Action::RequestMessageData(_)), Response::Unit) => Phase::MediaNext,
                (Some(Action::LookupMessage(_)), Response::Found(b)) => {
                    if b {
                        Phase::Mention
                    } else {
                        Phase::Done
                    }
                }
                (Some(Action::ReadMentionsMe), Response::MentionsMe(b)) => {
                    if b {
                        Phase::Mark
                    } else {
                        Phase::Done
                    }
                }
                (Some(Action::MarkMediaAndMentionRead), Response::Unit) => Phase::Done,
                _ => return Err(UnexpectedResponse),
            };
            self.pending = None;
            self.phase = next;
            Ok(())
        }
    }
}
