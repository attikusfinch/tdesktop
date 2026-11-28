/* Telegram Desktop Rust migration, GPL-3.0-or-later.
 * dialogs/dialogs_pinned_list.{h,cpp}, e8b22f48c1ba4900473b6982842e97a05c58ce2b.
 * Original notices: https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL */
//! Authoritative order/configuration and resumable native-effect protocol.
//! Key/history IDs are caller-provided logical tokens, never dereferenced here.
//! No Rust borrow spans a cache/lookup callback. Native vector edits are applied
//! before resumption; native code retains only a derived source-compatible view.

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct Key {
    pub id: u64,
    pub history: u64,
}
#[derive(Clone, Debug, PartialEq, Eq)]
pub struct PinnedList {
    filter: i32,
    limit: i32,
    data: Vec<Key>,
}
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct DomainError;
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum Family {
    Session,
    Saved,
    Forum,
    Histories,
}
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum Item {
    Peer(u64),
    Folder(i32),
    Community(u64),
    Topic(i32),
    History(Key),
}
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum Command {
    SetLimit(i32),
    Add(Key),
    Pin(Key, bool),
    Clear,
    Reorder(Key, Key),
    Apply(Family, usize),
}
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum Lookup {
    SessionHistory,
    Folder,
    ChannelLoaded,
    ChannelHistory,
    SavedPeer,
    SavedSublist,
    ForumTopic,
    FolderKnown,
    ClearFolder,
    RequireFolder,
    RequireUnpin,
}
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum Edit {
    Push(Key),
    Erase(usize),
    Rotate(usize),
    Swap(usize, usize),
    Take,
    Reserve(usize),
}
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum Action {
    Complete(Option<usize>),
    Edit(Edit),
    Cache { key: u64, filter: i32, index: i32 },
    Input { family: Family, index: usize },
    Count(Family),
    Lookup { kind: Lookup, identity: u64 },
}
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum Response {
    Unit,
    Item(Item),
    Key(Key),
    Token(u64),
    Bool(bool),
    Count(usize),
}
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
enum AfterAdd {
    ReturnPosition,
    Rotate,
    Discard,
}
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
enum Received {
    Add,
    Channel,
    ChannelHistory,
    FolderKnown(Key),
    Cleared(Key),
    SavedPeer,
    Required(Key),
    UnpinRequired(Key),
}
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
enum Work {
    Limit(i32),
    Add(Key, AfterAdd),
    Append(Key, AfterAdd),
    Added(usize, AfterAdd),
    Unpin(Key),
    Reindex(usize),
    FixedReindex(usize, usize),
    Cache(Key, i32),
    Lookup(Lookup, u64, Received),
    Input(Family, usize, usize),
    ClearOld(usize),
    Reserve(usize),
    Count(Family),
}
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
enum Waiting {
    Unit,
    Input(Family, usize, usize),
    Lookup(Received),
    Count(Family),
}
#[derive(Clone, Debug)]
pub struct Frame {
    start: Option<Command>,
    work: Vec<Work>,
    old: Vec<Key>,
    pending: Option<(Action, Waiting)>,
    result: Option<usize>,
}

fn valid(key: Key) -> Result<Key, DomainError> {
    if key.id == 0 {
        Err(DomainError)
    } else {
        Ok(key)
    }
}
fn index(value: usize) -> Result<i32, DomainError> {
    i32::try_from(value).map_err(|_| DomainError)
}
impl PinnedList {
    pub fn new(filter: i32, limit: i32) -> Result<Self, DomainError> {
        if limit <= 0 {
            return Err(DomainError);
        }
        Ok(Self {
            filter,
            limit,
            data: Vec::new(),
        })
    }
    pub fn filter(&self) -> i32 {
        self.filter
    }
    pub fn limit(&self) -> i32 {
        self.limit
    }
    pub fn order(&self) -> &[Key] {
        &self.data
    }

    /// Copy native memberwise state in place, retaining the allocation bound to
    /// any active method frame. Native bindings translate source IDs into the
    /// destination's canonical ID domain before calling this method.
    pub fn assign(
        &mut self,
        filter: i32,
        limit: i32,
        translated: &[Key],
    ) -> Result<(), DomainError> {
        if limit <= 0
            || translated.len() > i32::MAX as usize
            || translated.iter().any(|k| k.id == 0)
        {
            return Err(DomainError);
        }
        let data = translated.to_vec();
        self.filter = filter;
        self.limit = limit;
        self.data = data;
        Ok(())
    }
    /// Original vector move leaves its source empty with scalar configuration
    /// retained. Destination assignment and source emptying occur before any
    /// native method resumes; no callback occurs inside these native moves.
    pub fn clear_after_move(&mut self) {
        self.data = Vec::new();
    }
}
impl Frame {
    pub fn new(command: Command) -> Result<Self, DomainError> {
        match command {
            Command::SetLimit(n) if n <= 0 => return Err(DomainError),
            Command::Add(k) | Command::Pin(k, _) => {
                valid(k)?;
            }
            Command::Reorder(a, b) => {
                valid(a)?;
                valid(b)?;
            }
            Command::Apply(Family::Histories, n) => {
                index(n)?;
            }
            _ => (),
        }
        Ok(Self {
            start: Some(command),
            work: Vec::new(),
            old: Vec::new(),
            pending: None,
            result: None,
        })
    }
    fn emit(&mut self, action: Action, waiting: Waiting) -> Action {
        self.pending = Some((action, waiting));
        action
    }
    fn cache(&mut self, owner: &PinnedList, key: Key, at: i32) -> Action {
        self.emit(
            Action::Cache {
                key: key.id,
                filter: owner.filter,
                index: at,
            },
            Waiting::Unit,
        )
    }
    fn start(
        &mut self,
        owner: &mut PinnedList,
        command: Command,
    ) -> Result<Option<Action>, DomainError> {
        match command {
            Command::SetLimit(n) => {
                if owner.limit != n {
                    owner.limit = n;
                    self.work.push(Work::Limit(n));
                }
            }
            Command::Add(key) => self.work.push(Work::Add(key, AfterAdd::ReturnPosition)),
            Command::Pin(key, true) => self.work.push(Work::Add(key, AfterAdd::Rotate)),
            Command::Pin(key, false) => self.work.push(Work::Unpin(key)),
            Command::Clear => self.work.push(Work::Limit(0)),
            Command::Reorder(a, b) => {
                let i = owner
                    .data
                    .iter()
                    .position(|k| k.id == a.id)
                    .ok_or(DomainError)?;
                let j = owner
                    .data
                    .iter()
                    .position(|k| k.id == b.id)
                    .ok_or(DomainError)?;
                if i == j {
                    return Err(DomainError);
                }
                let ai = index(j + 1)?;
                let bi = index(i + 1)?;
                owner.data.swap(i, j);
                self.work.push(Work::Cache(b, bi));
                self.work.push(Work::Cache(a, ai));
                return Ok(Some(
                    self.emit(Action::Edit(Edit::Swap(i, j)), Waiting::Unit),
                ));
            }
            Command::Apply(Family::Histories, n) => {
                if owner.filter == 0 {
                    return Err(DomainError);
                }
                self.old = std::mem::take(&mut owner.data);
                self.work.push(Work::Reserve(n));
                return Ok(Some(self.emit(Action::Edit(Edit::Take), Waiting::Unit)));
            }
            Command::Apply(family, _) => {
                // Native range-for captures input begin/end AFTER clear's
                // synchronous callbacks, which may resize the input list.
                self.work.push(Work::Count(family));
                self.work.push(Work::Limit(0));
            }
        }
        Ok(None)
    }

    /// Return a staged effect, or repeat the same pending effect until resume.
    /// A domain error excludes original signed/iterator/precondition UB. Host
    /// must abandon the frame after an error; earlier effects are not rolled back.
    pub fn next(&mut self, owner: &mut PinnedList) -> Result<Action, DomainError> {
        if let Some((action, _)) = self.pending {
            return Ok(action);
        }
        if let Some(command) = self.start.take() {
            if let Some(action) = self.start(owner, command)? {
                return Ok(action);
            }
        }
        while let Some(work) = self.work.pop() {
            match work {
                Work::Limit(n) => {
                    if owner.data.len() > n as usize {
                        let key = *owner.data.last().ok_or(DomainError)?;
                        self.work.push(Work::Limit(n));
                        // applyLimit calls PUBLIC setPinned(false), including
                        // its folder-known/filter precondition before erasing.
                        self.work.push(Work::Lookup(
                            Lookup::RequireUnpin,
                            key.id,
                            Received::UnpinRequired(key),
                        ));
                    }
                }
                Work::Add(key, after) => {
                    if let Some(i) = owner.data.iter().position(|k| k.id == key.id) {
                        self.work.push(Work::Added(i, after));
                    } else {
                        self.work.push(Work::Append(key, after));
                        self.work.push(Work::Limit(owner.limit - 1));
                    }
                }
                Work::Append(key, after) => {
                    let at = owner.data.len();
                    let cached = index(at + 1)?;
                    owner.data.push(key);
                    self.work.push(Work::Added(at, after));
                    self.work.push(Work::Cache(key, cached));
                    return Ok(self.emit(Action::Edit(Edit::Push(key)), Waiting::Unit));
                }
                Work::Added(at, AfterAdd::ReturnPosition) => self.result = Some(at),
                Work::Added(at, AfterAdd::Rotate) if at != 0 => {
                    if at >= owner.data.len() {
                        return Err(DomainError);
                    }
                    owner.data[..=at].rotate_right(1);
                    self.work.push(Work::FixedReindex(0, at + 1));
                    return Ok(self.emit(Action::Edit(Edit::Rotate(at)), Waiting::Unit));
                }
                Work::Added(..) => (),
                Work::Unpin(key) => {
                    if let Some(at) = owner.data.iter().position(|k| k.id == key.id) {
                        owner.data.remove(at);
                        self.work.push(Work::Reindex(at));
                        self.work.push(Work::Cache(key, 0));
                        return Ok(self.emit(Action::Edit(Edit::Erase(at)), Waiting::Unit));
                    }
                }
                // Cache callbacks can erase entries; use the live order each step.
                Work::Reindex(at) => {
                    if let Some(&key) = owner.data.get(at) {
                        let cached = index(at + 1)?;
                        self.work.push(Work::Reindex(at + 1));
                        return Ok(self.cache(owner, key, cached));
                    }
                }
                Work::FixedReindex(at, end) if at < end => {
                    let key = *owner.data.get(at).ok_or(DomainError)?;
                    let cached = index(at + 1)?;
                    self.work.push(Work::FixedReindex(at + 1, end));
                    return Ok(self.cache(owner, key, cached));
                }
                Work::FixedReindex(..) => (),
                Work::Cache(key, cached) => return Ok(self.cache(owner, key, cached)),
                Work::Input(family, at, count) => {
                    if at < count {
                        return Ok(self.emit(
                            Action::Input { family, index: at },
                            Waiting::Input(family, at, count),
                        ));
                    }
                    if family == Family::Histories {
                        self.work.push(Work::ClearOld(0));
                    }
                }
                Work::Reserve(count) => {
                    owner.data.reserve(count);
                    self.work.push(Work::Input(Family::Histories, 0, count));
                    return Ok(self.emit(Action::Edit(Edit::Reserve(count)), Waiting::Unit));
                }
                Work::Count(family) => {
                    return Ok(self.emit(Action::Count(family), Waiting::Count(family)));
                }
                Work::ClearOld(at) => {
                    if let Some(&key) = self.old.get(at) {
                        self.work.push(Work::ClearOld(at + 1));
                        if key.history == 0 || !owner.data.iter().any(|k| k.history == key.history)
                        {
                            return Ok(self.cache(owner, key, 0));
                        }
                    }
                }
                Work::Lookup(kind, identity, received) => {
                    return Ok(
                        self.emit(Action::Lookup { kind, identity }, Waiting::Lookup(received))
                    );
                }
            }
        }
        Ok(Action::Complete(self.result))
    }

    /// Validate the response before changing the continuation. Native code owns
    /// input containers and reads their CURRENT indexed value at each Input.
    /// Count is captured at its source observation point (TL traversal starts
    /// after clear); structurally invalidated source iterators are
    /// outside the original defined domain. Folder-known preconditions and
    /// native owner identity checks remain native assertions, not new policy.
    pub fn resume(
        &mut self,
        owner: &mut PinnedList,
        response: Response,
    ) -> Result<(), DomainError> {
        let (_, waiting) = self.pending.ok_or(DomainError)?;
        match (waiting, response) {
            (Waiting::Unit, Response::Unit) => (),
            (Waiting::Count(family), Response::Count(count)) => {
                self.work.push(Work::Input(family, 0, count))
            }
            (Waiting::Input(family, at, count), Response::Item(item)) => {
                match (family, item) {
                    (Family::Histories, Item::History(key)) if key.id != 0 && key.history != 0 => {
                        let cached = index(at + 1)?;
                        owner.data.push(key);
                        self.work.push(Work::Input(family, at + 1, count));
                        self.work.push(Work::Cache(key, cached));
                        // The Push edit itself is still pending and requires
                        // native execution/ack before the cache callback.
                        self.pending = Some((Action::Edit(Edit::Push(key)), Waiting::Unit));
                        return Ok(());
                    }
                    (Family::Session | Family::Saved, Item::Peer(_))
                    | (Family::Session | Family::Saved, Item::Folder(_))
                    | (Family::Session | Family::Saved, Item::Community(_))
                    | (Family::Forum, Item::Topic(_)) => (),
                    _ => return Err(DomainError),
                }
                self.work.push(Work::Input(family, at + 1, count));
                match (family, item) {
                    (Family::Session, Item::Peer(id)) if id != 0 => {
                        self.work
                            .push(Work::Lookup(Lookup::SessionHistory, id, Received::Add))
                    }
                    (Family::Session, Item::Folder(id)) => self.work.push(Work::Lookup(
                        Lookup::Folder,
                        id as i64 as u64,
                        Received::Add,
                    )),
                    (Family::Session, Item::Community(id)) => {
                        self.work
                            .push(Work::Lookup(Lookup::ChannelLoaded, id, Received::Channel))
                    }
                    (Family::Saved, Item::Peer(id)) if id != 0 => {
                        self.work
                            .push(Work::Lookup(Lookup::SavedPeer, id, Received::SavedPeer))
                    }
                    (Family::Forum, Item::Topic(id)) => self.work.push(Work::Lookup(
                        Lookup::ForumTopic,
                        id as i64 as u64,
                        Received::Add,
                    )),
                    _ => (),
                }
            }
            (Waiting::Lookup(Received::Add), Response::Key(key)) => {
                valid(key)?;
                self.work.push(Work::Lookup(
                    Lookup::RequireFolder,
                    key.id,
                    Received::Required(key),
                ));
            }
            (Waiting::Lookup(Received::Channel), Response::Token(id)) => {
                if id != 0 {
                    self.work.push(Work::Lookup(
                        Lookup::ChannelHistory,
                        id,
                        Received::ChannelHistory,
                    ));
                }
            }
            (Waiting::Lookup(Received::ChannelHistory), Response::Key(key)) => {
                valid(key)?;
                self.work.push(Work::Lookup(
                    Lookup::FolderKnown,
                    key.id,
                    Received::FolderKnown(key),
                ));
            }
            (Waiting::Lookup(Received::FolderKnown(key)), Response::Bool(known)) => {
                if known {
                    self.work.push(Work::Lookup(
                        Lookup::RequireFolder,
                        key.id,
                        Received::Required(key),
                    ));
                } else {
                    self.work.push(Work::Lookup(
                        Lookup::ClearFolder,
                        key.id,
                        Received::Cleared(key),
                    ));
                }
            }
            (Waiting::Lookup(Received::Cleared(key)), Response::Unit) => self.work.push(
                Work::Lookup(Lookup::RequireFolder, key.id, Received::Required(key)),
            ),
            (Waiting::Lookup(Received::SavedPeer), Response::Token(id)) if id != 0 => self
                .work
                .push(Work::Lookup(Lookup::SavedSublist, id, Received::Add)),
            (Waiting::Lookup(Received::Required(key)), Response::Unit) => {
                self.work.push(Work::Add(key, AfterAdd::Discard))
            }
            (Waiting::Lookup(Received::UnpinRequired(key)), Response::Unit) => {
                self.work.push(Work::Unpin(key))
            }
            _ => return Err(DomainError),
        }
        self.pending = None;
        Ok(())
    }
}

use std::{
    mem::{align_of, size_of},
    ptr,
};
fn guarded<T>(operation: impl FnOnce() -> T) -> T {
    std::panic::catch_unwind(std::panic::AssertUnwindSafe(operation))
        .unwrap_or_else(|_| std::process::abort())
}
const OK: u8 = 0;
const DOMAIN: u8 = 2;
const CAPACITY: u8 = 3;
const INVALID: u8 = 255;
pub struct TgPinnedList {
    owner: PinnedList,
    frames: usize,
}
pub struct TgPinnedFrame {
    owner: *mut TgPinnedList,
    frame: Frame,
}
#[repr(C)]
#[derive(Clone, Copy, Debug, Default, PartialEq, Eq)]
pub struct TgPinnedKey {
    pub id: u64,
    pub history: u64,
}
#[repr(C)]
#[derive(Clone, Copy, Debug, Default, PartialEq, Eq)]
pub struct TgPinnedInfo {
    pub length: usize,
    pub filter: i32,
    pub limit: i32,
}
#[repr(C)]
#[derive(Clone, Copy, Debug, Default, PartialEq, Eq)]
pub struct TgPinnedCommand {
    pub first: TgPinnedKey,
    pub second: TgPinnedKey,
    pub count: usize,
    pub limit: i32,
    pub kind: u8,
    pub family: u8,
    pub pinned: u8,
    pub reserved: u8,
}
#[repr(C)]
#[derive(Clone, Copy, Debug, Default, PartialEq, Eq)]
pub struct TgPinnedAction {
    pub key: TgPinnedKey,
    pub identity: u64,
    pub first: usize,
    pub second: usize,
    pub filter: i32,
    pub index: i32,
    pub kind: u8,
    pub subkind: u8,
    pub has_position: u8,
    pub reserved: [u8; 5],
}
#[repr(C)]
#[derive(Clone, Copy, Debug, Default, PartialEq, Eq)]
pub struct TgPinnedResponse {
    pub key: TgPinnedKey,
    pub identity: u64,
    pub value: i32,
    pub kind: u8,
    pub subkind: u8,
    pub boolean: u8,
    pub reserved: u8,
}
impl From<TgPinnedKey> for Key {
    fn from(k: TgPinnedKey) -> Self {
        Self {
            id: k.id,
            history: k.history,
        }
    }
}
impl From<Key> for TgPinnedKey {
    fn from(k: Key) -> Self {
        Self {
            id: k.id,
            history: k.history,
        }
    }
}
// Validates arithmetic and alignment, not allocation, provenance, or lifetime.
fn span<T>(p: *const T, n: usize) -> Option<(usize, usize)> {
    let a = p as usize;
    if n == 0 && p.is_null() {
        return Some((0, 0));
    }
    if p.is_null() || !a.is_multiple_of(align_of::<T>()) {
        return None;
    }
    let bytes = n.checked_mul(size_of::<T>())?;
    if bytes > isize::MAX as usize {
        return None;
    }
    Some((a, a.checked_add(bytes)?))
}
fn disjoint(r: &[(usize, usize)]) -> bool {
    r.iter().enumerate().all(|(i, a)| {
        r[i + 1..]
            .iter()
            .all(|b| a.0 == a.1 || b.0 == b.1 || a.1 <= b.0 || b.1 <= a.0)
    })
}
fn ranges(r: &[Option<(usize, usize)>]) -> bool {
    let Some(v) = r.iter().copied().collect::<Option<Vec<_>>>() else {
        return false;
    };
    disjoint(&v)
}
fn family(n: u8) -> Option<Family> {
    Some(match n {
        0 => Family::Session,
        1 => Family::Saved,
        2 => Family::Forum,
        3 => Family::Histories,
        _ => return None,
    })
}
fn family_tag(f: Family) -> u8 {
    match f {
        Family::Session => 0,
        Family::Saved => 1,
        Family::Forum => 2,
        Family::Histories => 3,
    }
}
fn command(c: TgPinnedCommand) -> Option<Command> {
    if c.reserved != 0 {
        return None;
    }
    Some(match c.kind {
        0 => Command::SetLimit(c.limit),
        1 => Command::Add(c.first.into()),
        2 => Command::Pin(c.first.into(), c.pinned != 0),
        3 => Command::Clear,
        4 => Command::Reorder(c.first.into(), c.second.into()),
        5 => Command::Apply(family(c.family)?, c.count),
        _ => return None,
    })
}
fn response(r: TgPinnedResponse) -> Option<Response> {
    if r.reserved != 0 {
        return None;
    }
    Some(match r.kind {
        0 => Response::Unit,
        1 => Response::Item(match r.subkind {
            0 => Item::Peer(r.identity),
            1 => Item::Folder(r.value),
            2 => Item::Community(r.identity),
            3 => Item::Topic(r.value),
            4 => Item::History(r.key.into()),
            _ => return None,
        }),
        2 => Response::Key(r.key.into()),
        3 => Response::Token(r.identity),
        4 => Response::Bool(r.boolean != 0),
        5 => Response::Count(usize::try_from(r.identity).ok()?),
        _ => return None,
    })
}
fn action(a: Action) -> TgPinnedAction {
    let mut o = TgPinnedAction::default();
    match a {
        Action::Complete(p) => {
            if let Some(n) = p {
                o.has_position = 1;
                o.first = n
            }
        }
        Action::Edit(e) => {
            o.kind = 1;
            match e {
                Edit::Push(k) => o.key = k.into(),
                Edit::Erase(n) => {
                    o.subkind = 1;
                    o.first = n
                }
                Edit::Rotate(n) => {
                    o.subkind = 2;
                    o.first = n
                }
                Edit::Swap(a, b) => {
                    o.subkind = 3;
                    o.first = a;
                    o.second = b
                }
                Edit::Take => o.subkind = 4,
                Edit::Reserve(n) => {
                    o.subkind = 5;
                    o.first = n
                }
            }
        }
        Action::Cache { key, filter, index } => {
            o.kind = 2;
            o.key.id = key;
            o.filter = filter;
            o.index = index
        }
        Action::Input { family, index } => {
            o.kind = 3;
            o.subkind = family_tag(family);
            o.first = index
        }
        Action::Lookup { kind, identity } => {
            o.kind = 4;
            o.identity = identity;
            o.subkind = match kind {
                Lookup::SessionHistory => 0,
                Lookup::Folder => 1,
                Lookup::ChannelLoaded => 2,
                Lookup::ChannelHistory => 3,
                Lookup::SavedPeer => 4,
                Lookup::SavedSublist => 5,
                Lookup::ForumTopic => 6,
                Lookup::FolderKnown => 7,
                Lookup::ClearFolder => 8,
                Lookup::RequireFolder => 9,
                Lookup::RequireUnpin => 10,
            }
        }
        Action::Count(f) => {
            o.kind = 5;
            o.subkind = family_tag(f)
        }
    }
    o
}
#[unsafe(no_mangle)]
pub extern "C" fn tg_pinned_new(filter: i32, limit: i32) -> *mut TgPinnedList {
    guarded(|| {
        PinnedList::new(filter, limit).map_or(ptr::null_mut(), |owner| {
            Box::into_raw(Box::new(TgPinnedList { owner, frames: 0 }))
        })
    })
}
#[unsafe(no_mangle)]
/// # Safety
/// `p` is a live Rust-created handle synchronized against mutation/free.
pub unsafe extern "C" fn tg_pinned_clone(p: *const TgPinnedList) -> *mut TgPinnedList {
    guarded(|| {
        if span(p, 1).is_none() {
            return ptr::null_mut();
        } // SAFETY: caller guarantees a live synchronized handle.
        let owner = unsafe { &*p }.owner.clone();
        Box::into_raw(Box::new(TgPinnedList { owner, frames: 0 }))
    })
}
#[unsafe(no_mangle)]
/// # Safety
/// A nonnull `p` is uniquely owned, created by this ABI, freed once, and has no
/// active frames. Caller synchronizes destruction against every other access.
pub unsafe extern "C" fn tg_pinned_free(p: *mut TgPinnedList) {
    guarded(|| {
        if p.is_null() {
            return;
        }
        if span(p, 1).is_none() {
            std::process::abort()
        } // SAFETY: live unique handle is required by the caller.
        if unsafe { &*p }.frames != 0 {
            std::process::abort()
        } // SAFETY: ownership returns exactly once.
        drop(unsafe { Box::from_raw(p) });
    })
}
#[unsafe(no_mangle)]
/// # Safety
/// Live synchronized owner and aligned writable output are disjoint allocations.
pub unsafe extern "C" fn tg_pinned_info(p: *const TgPinnedList, out: *mut TgPinnedInfo) -> u8 {
    guarded(|| {
        if !ranges(&[span(p, 1), span(out, 1)]) {
            return INVALID;
        } // SAFETY: validated nonoverlap; caller guarantees live storage.
        let o = unsafe { &*p };
        let value = TgPinnedInfo {
            length: o.owner.order().len(),
            filter: o.owner.filter(),
            limit: o.owner.limit(),
        }; // SAFETY: output is live and writable.
        unsafe { out.write(value) };
        OK
    })
}
#[unsafe(no_mangle)]
/// # Safety
/// Owner, full writable capacity and writable `written` are live, synchronized,
/// aligned and pairwise disjoint. A null array requires zero capacity.
pub unsafe extern "C" fn tg_pinned_copy(
    p: *const TgPinnedList,
    out: *mut TgPinnedKey,
    capacity: usize,
    written: *mut usize,
) -> u8 {
    guarded(|| {
        if !ranges(&[span(p, 1), span(out, capacity), span(written, 1)]) {
            return INVALID;
        } // SAFETY: caller guarantees live synchronized handle and disjoint outputs.
        let o = unsafe { &*p };
        let data = o.owner.order();
        if capacity < data.len() {
            return CAPACITY;
        }
        for (i, k) in data.iter().enumerate() {
            // SAFETY: full capacity was checked and caller provides writable allocation.
            unsafe { out.add(i).write((*k).into()) };
        } // SAFETY: separate writable output.
        unsafe { written.write(data.len()) };
        OK
    })
}
#[unsafe(no_mangle)]
/// # Safety
/// Exclusive live owner and the initialized aligned input array are disjoint;
/// selected tokens obey the native binding contract. Null array requires zero
/// length. Caller retains any bindings referenced by suspended frames.
pub unsafe extern "C" fn tg_pinned_assign(
    p: *mut TgPinnedList,
    filter: i32,
    limit: i32,
    keys: *const TgPinnedKey,
    length: usize,
) -> u8 {
    guarded(|| {
        if !ranges(&[span(p, 1), span(keys, length)]) {
            return INVALID;
        }
        if limit <= 0 || length > i32::MAX as usize {
            return DOMAIN;
        }
        // SAFETY: validated full input span and caller guarantees initialized storage; no reference for null empty span.
        let input = if length == 0 {
            &[][..]
        } else {
            // SAFETY: the caller provides a live initialized input span.
            unsafe { std::slice::from_raw_parts(keys, length) }
        };
        let values: Vec<Key> = input.iter().copied().map(Into::into).collect(); // SAFETY: disjoint exclusive live owner.
        if unsafe { &mut *p }
            .owner
            .assign(filter, limit, &values)
            .is_ok()
        {
            OK
        } else {
            DOMAIN
        }
    })
}
#[unsafe(no_mangle)]
/// # Safety
/// Caller has exclusive access to a live owner; its allocation stays alive for
/// suspended frames. Native source mirror is reset at the same move boundary.
pub unsafe extern "C" fn tg_pinned_clear_after_move(p: *mut TgPinnedList) -> u8 {
    guarded(|| {
        if span(p, 1).is_none() {
            return INVALID;
        } // SAFETY: caller guarantees exclusive live owner.
        unsafe { &mut *p }.owner.clear_after_move();
        OK
    })
}
#[unsafe(no_mangle)]
/// # Safety
/// Exclusive live owner and initialized command are aligned and disjoint. Owner
/// outlives the returned frame and native effects execute only after Rust returns.
pub unsafe extern "C" fn tg_pinned_frame_new(
    p: *mut TgPinnedList,
    c: *const TgPinnedCommand,
) -> *mut TgPinnedFrame {
    guarded(|| {
        if !ranges(&[span(p, 1), span(c, 1)]) {
            return ptr::null_mut();
        } // SAFETY: command is initialized and disjoint from owner.
        let Some(cmd) = command(unsafe { c.read() }) else {
            return ptr::null_mut();
        };
        let Ok(frame) = Frame::new(cmd) else {
            return ptr::null_mut();
        }; // SAFETY: exclusive live owner.
        let o = unsafe { &mut *p };
        o.frames = o
            .frames
            .checked_add(1)
            .unwrap_or_else(|| std::process::abort());
        Box::into_raw(Box::new(TgPinnedFrame { owner: p, frame }))
    })
}
#[unsafe(no_mangle)]
/// # Safety
/// Nonnull frame was created by this ABI, is uniquely owned and freed once; its
/// bound owner remains live and exclusively synchronized throughout destruction.
pub unsafe extern "C" fn tg_pinned_frame_free(p: *mut TgPinnedFrame) {
    guarded(|| {
        if p.is_null() {
            return;
        }
        if span(p, 1).is_none() {
            std::process::abort()
        } // SAFETY: caller returns a live frame exactly once and its bound owner lives.
        let f = unsafe { Box::from_raw(p) };
        if !ranges(&[span(&*f as *const TgPinnedFrame, 1), span(f.owner, 1)]) {
            std::process::abort()
        } // SAFETY: bound owner is live, disjoint and exclusively synchronized.
        let o = unsafe { &mut *f.owner };
        o.frames = o
            .frames
            .checked_sub(1)
            .unwrap_or_else(|| std::process::abort());
    })
}
#[unsafe(no_mangle)]
/// # Safety
/// Owner, its bound live frame and aligned writable output are pairwise disjoint
/// and exclusively synchronized. Host applies each returned effect per header.
pub unsafe extern "C" fn tg_pinned_next(
    p: *mut TgPinnedList,
    f: *mut TgPinnedFrame,
    out: *mut TgPinnedAction,
) -> u8 {
    guarded(|| {
        if !ranges(&[span(p, 1), span(f, 1), span(out, 1)]) {
            return INVALID;
        } // SAFETY: all spans disjoint and caller guarantees handles live.
        let frame = unsafe { &mut *f };
        if frame.owner != p {
            return INVALID;
        } // SAFETY: exclusive owner is disjoint from frame and output.
        let owner = unsafe { &mut *p };
        match frame.frame.next(&mut owner.owner) {
            Ok(a) => {
                // SAFETY: output is writable and disjoint.
                unsafe { out.write(action(a)) };
                OK
            }
            Err(_) => DOMAIN,
        }
    })
}
#[unsafe(no_mangle)]
/// # Safety
/// Live owner, its live frame and initialized aligned response are disjoint and
/// exclusively synchronized; the response acknowledges the pending native effect.
pub unsafe extern "C" fn tg_pinned_resume(
    p: *mut TgPinnedList,
    f: *mut TgPinnedFrame,
    r: *const TgPinnedResponse,
) -> u8 {
    guarded(|| {
        if !ranges(&[span(p, 1), span(f, 1), span(r, 1)]) {
            return INVALID;
        } // SAFETY: response initialized and disjoint.
        let Some(response) = response(unsafe { r.read() }) else {
            return INVALID;
        }; // SAFETY: live exclusive frame per contract.
        let frame = unsafe { &mut *f };
        if frame.owner != p {
            return INVALID;
        } // SAFETY: disjoint exclusive live owner.
        let owner = unsafe { &mut *p };
        if frame.frame.resume(&mut owner.owner, response).is_ok() {
            OK
        } else {
            DOMAIN
        }
    })
}
