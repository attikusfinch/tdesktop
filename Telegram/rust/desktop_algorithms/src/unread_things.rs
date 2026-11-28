use std::panic::{catch_unwind, AssertUnwindSafe};

fn guarded<R>(operation: impl FnOnce() -> R) -> R {
    match catch_unwind(AssertUnwindSafe(operation)) {
        Ok(value) => value,
        Err(_) => std::process::abort(),
    }
}
mod list {
    /* Telegram Desktop Rust migration, GPL-3.0-or-later.
     * history/history_unread_things.{h,cpp}, e8b22f48c1ba4900473b6982842e97a05c58ce2b.
     * Original notices: https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL */
    //! Unread-thing List values and captured ConstProxy query projection.
    //! Native MsgId is transported as signed i64. The native flat_set used by ids()
    //! is a derived borrowed view; counts and IDs are authoritative here.
    //! Proxy continuations are implemented in the flow module.

    use std::collections::BTreeSet;

    #[derive(Clone, Debug, Default, PartialEq, Eq)]
    pub struct UnreadList {
        count: Option<i32>,
        ids: BTreeSet<i64>,
    }

    #[derive(Clone, Copy, Debug, Default, PartialEq, Eq)]
    pub struct View {
        pub length: usize,
        pub min: i64,
        pub max: i64,
        pub count: i32,
        pub loaded: i32,
        pub has: bool,
        pub count_known: bool,
    }

    impl UnreadList {
        pub fn ids(&self) -> &BTreeSet<i64> {
            &self.ids
        }
        pub fn set_count(&mut self, count: i32) {
            self.count = Some(count);
        }
        pub fn insert(&mut self, id: i64) {
            self.ids.insert(id);
        }
        pub fn erase(&mut self, id: i64) {
            self.ids.remove(&id);
        }
        pub fn clear(&mut self) {
            self.ids.clear();
        }
        pub fn contains(&self, id: i64) -> bool {
            self.ids.contains(&id)
        }
        pub fn take_for_move(&mut self) -> Self {
            Self {
                // The original optional<int> retains its source tag/value on move.
                count: self.count,
                ids: std::mem::take(&mut self.ids),
            }
        }

        pub fn view(&self, fallback: i32) -> View {
            View {
                length: self.ids.len(),
                min: self.ids.first().copied().unwrap_or(0),
                max: self.ids.last().copied().unwrap_or(0),
                count: self.count.unwrap_or(fallback),
                // The pinned MSVC List::loadedCount returns size_t as int. Preserve
                // that target's truncating conversion without introducing a limit.
                loaded: self.ids.len() as i32,
                has: self.count.is_some_and(|count| count > 0),
                count_known: self.count.is_some(),
            }
        }
    }

    /// `list` is the List CAPTURED when the native ConstProxy was constructed.
    /// It must not be replaced by a later-created current All. Native code retains
    /// that captured pointer/lifetime; Rust borrows only during this pure query.
    pub fn captured_view(list: Option<&UnreadList>, known: bool, fallback: i32) -> View {
        match list {
            Some(list) => list.view(fallback),
            None => View {
                count: if known { 0 } else { fallback },
                count_known: known,
                ..View::default()
            },
        }
    }
}
mod flow {
    /* Telegram Desktop Rust migration, GPL-3.0-or-later.
     * history/history_unread_things.cpp, e8b22f48c1ba4900473b6982842e97a05c58ce2b.
     * Original notices: https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL */
    //! Independent Proxy control continuation. It owns NO List/All/thread pointer.
    //! Native context supplies current observations and executes effects after Rust
    //! returns. All/List destruction is permitted while this independent frame lives,
    //! provided the native caller observes the original captured-pointer and weak
    //! lifetime domain. No borrowed native object or Rust List crosses an effect.

    #[derive(Clone, Copy, Debug, PartialEq, Eq)]
    pub enum Thing {
        Mentions,
        Reactions,
        PollVotes,
    }
    impl Thing {
        fn index(self) -> usize {
            match self {
                Self::Mentions => 0,
                Self::Reactions => 1,
                Self::PollVotes => 2,
            }
        }
    }
    #[derive(Clone, Copy, Debug, PartialEq, Eq)]
    pub enum Command {
        SetCount(i32),
        Add { id: i64, new: bool },
        Erase(i64),
        Clear,
        AddSlice { already_loaded: i32 },
        CheckAdd { id: i64, resolved: bool },
    }
    #[derive(Clone, Copy, Debug, PartialEq, Eq)]
    pub enum Query {
        DataExists,
        List,
        Counts,
        CapturedCount,
        InChatList,
        Broadcast,
        Contains(i64),
        SliceFullCount,
        SliceMessages,
        Alive,
        ItemMatches,
        LookupMessage(i64),
    }
    #[derive(Clone, Copy, Debug, PartialEq, Eq)]
    pub enum Action {
        Complete(Option<bool>),
        Query(Query),
        SetKnown,
        CreateAll { known: bool },
        DropAll,
        ClearList,
        SetListCount(i32),
        Insert(i64),
        Erase(i64),
        LogClamp,
        HasChanged(bool),
        Notify,
        BindSlice,
        AddMessage(usize),
        SetPollVote,
        InsertCurrentItem,
        AddToUnreadThings,
        RequestMessage(i64),
    }
    #[derive(Clone, Copy, Debug, Default, PartialEq, Eq)]
    pub struct ListInfo {
        /// Original count() with its default -1 fallback, not a clamped count.
        pub count: i32,
        pub loaded: i32,
        pub max: i64,
    }
    #[derive(Clone, Copy, Debug, PartialEq, Eq)]
    pub enum Response {
        Unit,
        Bool(bool),
        List(ListInfo),
        Counts([i32; 3]),
        Count(i32),
        Length(usize),
    }
    #[derive(Clone, Copy, Debug, PartialEq, Eq)]
    pub enum Error {
        Domain,
        Response,
    }
    #[derive(Clone, Copy, Debug)]
    enum Work {
        Start(Command),
        SetCount(i32),
        CountReady(i32),
        CountAfterLoaded(i32),
        Read(Query, Got),
        Effect(Action),
        Return(bool),
        AddReady { id: i64, new: bool },
        AddCount(i32),
        SliceNext(usize),
        SliceMatched(usize),
        SliceInserted(usize),
    }
    #[derive(Clone, Copy, Debug)]
    enum Got {
        Unit,
        CountData(i32),
        CountLoaded(i32),
        CountOthers(i32),
        CountChat(bool),
        AddBroadcast { id: i64, new: bool },
        AddData { id: i64, new: bool },
        AddInfo { id: i64, new: bool },
        AddContains { id: i64, count: i32 },
        EraseData(i64),
        EraseInfo,
        ClearData,
        ClearCaptured,
        SliceInitial,
        SliceCount,
        SliceLength,
        SliceAliveStart,
        SliceAliveItem(usize),
        SliceMatch(usize),
        SliceDataInsert(usize),
        SliceFallbackData,
        SliceFallbackInfo,
        SliceAliveNotify,
        CheckData { id: i64, resolved: bool },
        CheckInfo { id: i64, resolved: bool },
        CheckLookup { id: i64, resolved: bool },
        CheckMatch,
    }
    impl Got {
        fn accepts(self, response: Response) -> bool {
            match self {
                Self::Unit => matches!(response, Response::Unit),
                Self::CountLoaded(_)
                | Self::AddInfo { .. }
                | Self::EraseInfo
                | Self::SliceFallbackInfo
                | Self::CheckInfo { .. } => matches!(response, Response::List(_)),
                Self::CountOthers(_) => matches!(response, Response::Counts(_)),
                Self::ClearCaptured | Self::SliceCount => matches!(response, Response::Count(_)),
                Self::SliceLength => matches!(response, Response::Length(_)),
                _ => matches!(response, Response::Bool(_)),
            }
        }
    }

    #[derive(Debug)]
    pub struct Frame {
        thing: Thing,
        known: bool,
        work: Vec<Work>,
        pending: Option<(Action, Got)>,
        result: Option<bool>,
        failed: bool,
        full_count: i32,
        messages: usize,
        added: bool,
    }
    impl Frame {
        pub fn new(thing: Thing, known: bool, command: Command) -> Result<Self, Error> {
            if thing == Thing::Mentions && matches!(command, Command::CheckAdd { .. }) {
                return Err(Error::Domain);
            }
            Ok(Self {
                thing,
                known,
                work: vec![Work::Start(command)],
                pending: None,
                result: None,
                failed: false,
                full_count: 0,
                messages: 0,
                added: false,
            })
        }
        pub fn thing(&self) -> Thing {
            self.thing
        }
        fn emit(&mut self, action: Action, got: Got) -> Action {
            self.pending = Some((action, got));
            action
        }
        fn read(&mut self, query: Query, got: Got) {
            self.work.push(Work::Read(query, got));
        }
        fn effect(&mut self, action: Action) {
            self.work.push(Work::Effect(action));
        }
        fn slice_count(&mut self, count: i32) {
            self.read(Query::Alive, Got::SliceAliveNotify);
            self.work.push(Work::SetCount(count));
        }
        fn slice_begin(&mut self) {
            self.read(Query::SliceFullCount, Got::SliceCount);
            self.effect(Action::BindSlice);
        }
        fn add_insert(&mut self, id: i64, count: i32) {
            self.work.push(Work::Return(true));
            self.work.push(Work::AddCount(count));
            self.effect(Action::Insert(id));
        }
        /// No owner parameter: original All may have been reset between effects.
        /// Repeats pending actions. Evaluated signed overflow poisons the frame;
        /// earlier effects are not undone and the failed frame must be discarded.
        pub fn next_action(&mut self) -> Result<Action, Error> {
            if self.failed {
                return Err(Error::Domain);
            }
            let result = self.advance();
            if result.is_err() {
                self.failed = true;
            }
            result
        }
        fn advance(&mut self) -> Result<Action, Error> {
            if let Some((a, _)) = self.pending {
                return Ok(a);
            }
            while let Some(work) = self.work.pop() {
                match work {
                    Work::Start(command) => match command {
                        Command::SetCount(count) => self.work.push(Work::SetCount(count)),
                        Command::Add { id, new } => {
                            self.read(Query::Broadcast, Got::AddBroadcast { id, new })
                        }
                        Command::Erase(id) => self.read(Query::DataExists, Got::EraseData(id)),
                        Command::Clear => self.read(Query::DataExists, Got::ClearData),
                        Command::AddSlice { already_loaded } => {
                            if already_loaded == 0 {
                                self.read(Query::DataExists, Got::SliceInitial);
                            } else {
                                self.slice_begin();
                            }
                        }
                        Command::CheckAdd { id, resolved } => {
                            self.read(Query::DataExists, Got::CheckData { id, resolved })
                        }
                    },
                    Work::SetCount(count) => {
                        self.read(Query::DataExists, Got::CountData(count));
                        if !self.known {
                            self.effect(Action::SetKnown);
                        }
                    }
                    Work::CountReady(count) => {
                        self.read(Query::List, Got::CountLoaded(count));
                        if count == 0 {
                            self.effect(Action::ClearList);
                        }
                    }
                    Work::CountAfterLoaded(count) => {
                        self.read(Query::Counts, Got::CountOthers(count))
                    }
                    Work::Read(query, got) => return Ok(self.emit(Action::Query(query), got)),
                    Work::Effect(action) => return Ok(self.emit(action, Got::Unit)),
                    Work::Return(result) => self.result = Some(result),
                    Work::AddReady { id, new } => self.read(Query::List, Got::AddInfo { id, new }),
                    Work::AddCount(count) => self
                        .work
                        .push(Work::SetCount(count.checked_add(1).ok_or(Error::Domain)?)),
                    Work::SliceNext(index) => {
                        if index < self.messages {
                            self.read(Query::Alive, Got::SliceAliveItem(index + 1));
                            self.effect(Action::AddMessage(index));
                        } else if self.added {
                            self.slice_count(self.full_count);
                        } else {
                            self.read(Query::DataExists, Got::SliceFallbackData);
                        }
                    }
                    Work::SliceMatched(next) => {
                        self.read(Query::ItemMatches, Got::SliceMatch(next));
                        if self.thing == Thing::PollVotes {
                            self.effect(Action::SetPollVote);
                        }
                    }
                    Work::SliceInserted(next) => {
                        self.added = true;
                        self.work.push(Work::SliceNext(next));
                    }
                }
            }
            Ok(Action::Complete(self.result))
        }

        /// Respond after the exact native query/effect. Wrong response type preserves
        /// the pending action; it does not advance or poison a valid frame.
        pub fn resume(&mut self, response: Response) -> Result<(), Error> {
            if self.failed {
                return Err(Error::Domain);
            }
            let Some((_, got)) = self.pending else {
                return Err(Error::Response);
            };
            if !got.accepts(response) {
                return Err(Error::Response);
            }
            self.pending = None;
            match (got, response) {
                (Got::Unit, Response::Unit) => {}
                (Got::CountData(count), Response::Bool(exists)) => {
                    if exists || count != 0 {
                        self.work.push(Work::CountReady(count));
                        if !exists {
                            self.effect(Action::CreateAll { known: self.known });
                        }
                    }
                }
                (Got::CountLoaded(count), Response::List(info)) => {
                    self.work
                        .push(Work::CountAfterLoaded(count.max(info.loaded)));
                    if info.loaded > count {
                        self.effect(Action::LogClamp);
                    }
                }
                (Got::CountOthers(count), Response::Counts(counts)) => {
                    let had = counts[self.thing.index()] > 0;
                    let others_empty = counts
                        .iter()
                        .enumerate()
                        .all(|(i, &v)| i == self.thing.index() || v == 0);
                    let has = count > 0;
                    if has != had {
                        self.read(Query::InChatList, Got::CountChat(has));
                    }
                    self.effect(if count == 0 && others_empty {
                        Action::DropAll
                    } else {
                        Action::SetListCount(count)
                    });
                }
                (Got::CountChat(has), Response::Bool(in_chat)) => {
                    if in_chat {
                        self.effect(Action::HasChanged(has));
                    }
                }
                (Got::AddBroadcast { id, new }, Response::Bool(broadcast)) => {
                    if broadcast {
                        self.result = Some(false);
                    } else {
                        self.read(Query::DataExists, Got::AddData { id, new });
                    }
                }
                (Got::AddData { id, new }, Response::Bool(exists)) => {
                    self.work.push(Work::AddReady { id, new });
                    if !exists {
                        self.effect(Action::CreateAll { known: self.known });
                    }
                }
                (Got::AddInfo { id, new }, Response::List(info)) => {
                    if info.count >= 0 && info.loaded >= info.count {
                        if new {
                            self.add_insert(id, info.count);
                        } else {
                            self.read(
                                Query::Contains(id),
                                Got::AddContains {
                                    id,
                                    count: info.count,
                                },
                            );
                        }
                    } else if info.loaded > 0 && !new {
                        self.work.push(Work::Return(true));
                        self.effect(Action::Insert(id));
                    } else {
                        self.result = Some(false);
                    }
                }
                (Got::AddContains { id, count }, Response::Bool(contains)) => {
                    if contains {
                        self.result = Some(false);
                    } else {
                        self.add_insert(id, count);
                    }
                }
                (Got::EraseData(id), Response::Bool(exists)) => {
                    if exists {
                        self.read(Query::List, Got::EraseInfo);
                        self.effect(Action::Erase(id));
                    }
                }
                (Got::EraseInfo, Response::List(info)) => {
                    self.effect(Action::Notify);
                    if info.count > 0 {
                        self.work.push(Work::SetCount(info.count - 1));
                    }
                }
                (Got::ClearData, Response::Bool(exists)) => {
                    if exists {
                        self.read(Query::CapturedCount, Got::ClearCaptured);
                    }
                }
                (Got::ClearCaptured, Response::Count(count)) => {
                    if count != 0 {
                        self.effect(Action::Notify);
                        self.work.push(Work::SetCount(0));
                        self.effect(Action::ClearList);
                    }
                }
                (Got::SliceInitial, Response::Bool(exists)) => {
                    self.slice_begin();
                    if exists {
                        self.effect(Action::ClearList);
                    }
                }
                (Got::SliceCount, Response::Count(count)) => {
                    self.full_count = count;
                    self.read(Query::SliceMessages, Got::SliceLength);
                }
                (Got::SliceLength, Response::Length(length)) => {
                    self.messages = length;
                    self.read(Query::Alive, Got::SliceAliveStart);
                }
                (Got::SliceAliveStart, Response::Bool(alive)) => {
                    if alive {
                        self.work.push(Work::SliceNext(0));
                    } else {
                        self.work.clear();
                    }
                }
                (Got::SliceAliveItem(next), Response::Bool(alive)) => {
                    if alive {
                        self.work.push(Work::SliceMatched(next));
                    } else {
                        self.work.clear();
                    }
                }
                (Got::SliceMatch(next), Response::Bool(matches)) => {
                    if matches {
                        self.read(Query::DataExists, Got::SliceDataInsert(next));
                    } else {
                        self.work.push(Work::SliceNext(next));
                    }
                }
                (Got::SliceDataInsert(next), Response::Bool(exists)) => {
                    self.work.push(Work::SliceInserted(next));
                    self.effect(Action::InsertCurrentItem);
                    if !exists {
                        self.effect(Action::CreateAll { known: self.known });
                    }
                }
                (Got::SliceFallbackData, Response::Bool(exists)) => {
                    if exists {
                        self.read(Query::List, Got::SliceFallbackInfo);
                    } else {
                        self.slice_count(0);
                    }
                }
                (Got::SliceFallbackInfo, Response::List(info)) => self.slice_count(info.loaded),
                (Got::SliceAliveNotify, Response::Bool(alive)) => {
                    if alive {
                        self.effect(Action::Notify);
                    }
                }
                (Got::CheckData { id, resolved }, Response::Bool(exists)) => {
                    if exists {
                        self.read(Query::List, Got::CheckInfo { id, resolved });
                    }
                }
                (Got::CheckInfo { id, resolved }, Response::List(info)) => {
                    if info.loaded != 0 && info.max > id {
                        self.read(Query::LookupMessage(id), Got::CheckLookup { id, resolved });
                    }
                }
                (Got::CheckLookup { id, resolved }, Response::Bool(found)) => {
                    if found {
                        self.read(Query::ItemMatches, Got::CheckMatch);
                    } else if !resolved {
                        self.effect(Action::RequestMessage(id));
                    }
                }
                (Got::CheckMatch, Response::Bool(matches)) => {
                    if matches {
                        self.effect(Action::AddToUnreadThings);
                    }
                }
                _ => unreachable!("Response was validated before consuming pending action"),
            }
            Ok(())
        }
    }
}
mod list_ffi {
    /* Telegram Desktop Rust migration, GPL-3.0-or-later.
     * history/history_unread_things.{h,cpp}, e8b22f48c1ba4900473b6982842e97a05c58ce2b.
     * Original notices: https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL */
    //! Bounded List value boundary; no native pointers or control frames are retained.
    use super::list::{captured_view, UnreadList};
    use std::{
        mem::{align_of, size_of},
        ptr,
    };

    const INVALID: u8 = 255;
    const CAPACITY: u8 = 3;

    /// Opaque owner, allocated and freed by Rust.
    pub struct TgUnreadThingsList {
        list: UnreadList,
    }
    /// Fixed C view. Reserved bytes are always zero.
    #[repr(C)]
    #[derive(Clone, Copy, Debug, Default, PartialEq, Eq)]
    pub struct TgUnreadThingsView {
        pub length: usize,
        pub min: i64,
        pub max: i64,
        pub count: i32,
        pub loaded: i32,
        pub has: u8,
        pub count_known: u8,
        pub reserved: [u8; 6],
    }

    // Shape checks do not establish provenance, allocation, initialization or lifetime.
    fn span<T>(p: *const T, n: usize, null_empty: bool) -> Option<(usize, usize)> {
        if p.is_null() {
            return if n == 0 && null_empty {
                Some((0, 0))
            } else {
                None
            };
        }
        let start = p as usize;
        if !start.is_multiple_of(align_of::<T>()) {
            return None;
        }
        let bytes = n.checked_mul(size_of::<T>())?;
        if bytes > isize::MAX as usize {
            return None;
        }
        Some((start, start.checked_add(bytes)?))
    }
    fn overlaps(a: (usize, usize), b: (usize, usize)) -> bool {
        a.0 < a.1 && b.0 < b.1 && a.0 < b.1 && b.0 < a.1
    }
    fn handle(p: *const TgUnreadThingsList) -> Option<(usize, usize)> {
        span(p, 1, false)
    }

    /// Creates an unknown, empty List. Allocation failure aborts.
    #[unsafe(no_mangle)]
    pub extern "C" fn tg_unread_list_new() -> *mut TgUnreadThingsList {
        super::guarded(|| {
            Box::into_raw(Box::new(TgUnreadThingsList {
                list: UnreadList::default(),
            }))
        })
    }
    /// Copies a List into an independent owner; invalid shape returns null.
    ///
    /// # Safety
    /// A non-null source must be a live matching owner, synchronized against mutation/free.
    #[unsafe(no_mangle)]
    pub unsafe extern "C" fn tg_unread_list_clone(
        p: *const TgUnreadThingsList,
    ) -> *mut TgUnreadThingsList {
        super::guarded(|| {
            if handle(p).is_none() {
                return ptr::null_mut();
            }
            // SAFETY: shape checked; caller guarantees live provenance and shared access.
            let list = unsafe { &*p }.list.clone();
            Box::into_raw(Box::new(TgUnreadThingsList { list }))
        })
    }
    /// Moves IDs to a new owner while preserving the source count tag and value.
    ///
    /// # Safety
    /// A non-null source must be a live matching owner with exclusive access.
    #[unsafe(no_mangle)]
    pub unsafe extern "C" fn tg_unread_list_take(
        p: *mut TgUnreadThingsList,
    ) -> *mut TgUnreadThingsList {
        super::guarded(|| {
            if handle(p).is_none() {
                return ptr::null_mut();
            }
            // SAFETY: shape checked; caller guarantees live provenance and exclusive access.
            let list = unsafe { &mut *p }.list.take_for_move();
            Box::into_raw(Box::new(TgUnreadThingsList { list }))
        })
    }
    /// Frees a List; null or invalid shape is ignored.
    ///
    /// # Safety
    /// A non-null, correctly shaped pointer must be a live owner transferred exactly once,
    /// with exclusive access and no subsequent use.
    #[unsafe(no_mangle)]
    pub unsafe extern "C" fn tg_unread_list_free(p: *mut TgUnreadThingsList) {
        super::guarded(|| {
            if handle(p).is_some() {
                // SAFETY: caller transfers the live allocation exactly once.
                drop(unsafe { Box::from_raw(p) });
            }
        });
    }
    /// Queries the captured List or captured absence.
    ///
    /// # Safety
    /// A non-null List must be live and synchronized; output must be a live, initialized,
    /// exclusively writable record disjoint from the entire owner. No pointer is retained.
    #[unsafe(no_mangle)]
    pub unsafe extern "C" fn tg_unread_list_query(
        p: *const TgUnreadThingsList,
        known: u8,
        fallback: i32,
        out: *mut TgUnreadThingsView,
    ) -> u8 {
        super::guarded(|| {
            let Some(o) = span(out, 1, false) else {
                return INVALID;
            };
            let h = if p.is_null() {
                None
            } else {
                match handle(p) {
                    Some(h) if !overlaps(h, o) => Some(h),
                    _ => return INVALID,
                }
            };
            // SAFETY: shapes and overlap checked; caller supplies live synchronized allocations.
            let list = h.map(|_| unsafe { &(*p).list });
            let v = captured_view(list, known != 0, fallback);
            let result = TgUnreadThingsView {
                length: v.length,
                min: v.min,
                max: v.max,
                count: v.count,
                loaded: v.loaded,
                has: u8::from(v.has),
                count_known: u8::from(v.count_known),
                reserved: [0; 6],
            };
            // SAFETY: output is valid and exclusive by contract, and disjoint from owner.
            unsafe { out.write(result) };
            0
        })
    }

    macro_rules! mutation {
    ($name:ident, $method:ident $(, $arg:ident : $ty:ty)?) => {
        /// Mutates the List independently of its other fields; invalid shape returns 255.
        ///
        /// # Safety
        /// A non-null pointer must be a live matching owner with exclusive access.
        #[unsafe(no_mangle)]
        pub unsafe extern "C" fn $name(p: *mut TgUnreadThingsList $(, $arg: $ty)?) -> u8 {
            super::guarded(|| {
                if handle(p).is_none() { return INVALID; }
                // SAFETY: shape checked; caller guarantees live provenance and exclusive access.
                unsafe { &mut *p }.list.$method($($arg)?);
                0
            })
        }
    };
}
    mutation!(tg_unread_list_set_count, set_count, count: i32);
    mutation!(tg_unread_list_insert, insert, id: i64);
    mutation!(tg_unread_list_erase, erase, id: i64);
    mutation!(tg_unread_list_clear, clear);
    /// Returns membership as 0/1, or 255 on invalid shape.
    ///
    /// # Safety
    /// A non-null pointer must be a live matching owner synchronized against mutation/free.
    #[unsafe(no_mangle)]
    pub unsafe extern "C" fn tg_unread_list_contains(p: *const TgUnreadThingsList, id: i64) -> u8 {
        super::guarded(|| {
            if handle(p).is_none() {
                return INVALID;
            }
            // SAFETY: shape checked; caller guarantees live provenance and shared access.
            u8::from(unsafe { &*p }.list.contains(id))
        })
    }
    /// Copies ordered IDs, writing only the prefix and success length.
    ///
    /// # Safety
    /// Owner must be live and synchronized; the whole capacity array and written record
    /// must be initialized, live, exclusively writable single allocations. All spans must
    /// be pairwise disjoint. Null array is allowed only for zero capacity. Caller provides
    /// provenance, lifetimes and synchronization; no pointers are retained.
    #[unsafe(no_mangle)]
    pub unsafe extern "C" fn tg_unread_list_copy_ids(
        p: *const TgUnreadThingsList,
        out: *mut i64,
        capacity: usize,
        written: *mut usize,
    ) -> u8 {
        super::guarded(|| {
            let Some(h) = handle(p) else {
                return INVALID;
            };
            let Some(a) = span(out, capacity, true) else {
                return INVALID;
            };
            let Some(w) = span(written, 1, false) else {
                return INVALID;
            };
            if overlaps(h, a) || overlaps(h, w) || overlaps(a, w) {
                return INVALID;
            }
            // SAFETY: shape and disjointness checked; caller guarantees owner provenance.
            let ids = unsafe { &*p }.list.ids();
            if capacity < ids.len() {
                return CAPACITY;
            }
            for (index, id) in ids.iter().enumerate() {
                // SAFETY: capacity covers all IDs and caller guarantees the writable array.
                unsafe { out.add(index).write(*id) };
            }
            // SAFETY: caller guarantees writable disjoint record.
            unsafe { written.write(ids.len()) };
            0
        })
    }
}
mod flow_ffi {
    /* Telegram Desktop Rust migration, GPL-3.0-or-later.
     * history/history_unread_things.cpp, e8b22f48c1ba4900473b6982842e97a05c58ce2b.
     * Original notices: https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL */
    //! Independent continuation ABI; no caller pointers are retained.
    use super::flow::{Action, Command, Error, Frame, ListInfo, Query, Response, Thing};
    use std::mem::{align_of, size_of};
    use std::ptr;

    #[repr(C)]
    #[derive(Clone, Copy, Default, Debug, PartialEq, Eq)]
    pub struct TgUnreadFlowCommand {
        pub id: i64,
        pub value: i32,
        pub kind: u8,
        pub thing: u8,
        pub known: u8,
        pub flag: u8,
        pub reserved: [u8; 8],
    }
    #[repr(C)]
    #[derive(Clone, Copy, Default, Debug, PartialEq, Eq)]
    pub struct TgUnreadFlowAction {
        pub id: i64,
        pub index: usize,
        pub count: i32,
        pub kind: u8,
        pub query: u8,
        pub thing: u8,
        pub has_result: u8,
        pub result: u8,
        pub known: u8,
        pub reserved: [u8; 6],
    }
    #[repr(C)]
    #[derive(Clone, Copy, Default, Debug, PartialEq, Eq)]
    pub struct TgUnreadFlowResponse {
        pub max: i64,
        pub length: usize,
        pub count: i32,
        pub loaded: i32,
        pub counts: [i32; 3],
        pub kind: u8,
        pub boolean: u8,
        pub reserved: [u8; 2],
    }
    /// Rust-owned opaque continuation.
    pub struct TgUnreadFlow {
        frame: Frame,
    }

    fn span<T>(p: *const T) -> Option<(usize, usize)> {
        let start = p as usize;
        if start == 0
            || !start.is_multiple_of(align_of::<T>())
            || size_of::<T>() > isize::MAX as usize
        {
            return None;
        }
        let end = start.checked_add(size_of::<T>())?;
        Some((start, end))
    }
    fn disjoint<T, U>(a: *const T, b: *const U) -> bool {
        match (span(a), span(b)) {
            (Some((a, ae)), Some((b, be))) => ae <= b || be <= a,
            _ => false,
        }
    }
    fn wire(action: Action, thing: Thing) -> TgUnreadFlowAction {
        let mut out = TgUnreadFlowAction {
            thing: thing as u8,
            ..Default::default()
        };
        match action {
            Action::Complete(result) => {
                if let Some(value) = result {
                    out.has_result = 1;
                    out.result = value as u8;
                }
            }
            Action::Query(query) => {
                out.kind = 1;
                out.query = match query {
                    Query::DataExists => 0,
                    Query::List => 1,
                    Query::Counts => 2,
                    Query::CapturedCount => 3,
                    Query::InChatList => 4,
                    Query::Broadcast => 5,
                    Query::Contains(id) => {
                        out.id = id;
                        6
                    }
                    Query::SliceFullCount => 7,
                    Query::SliceMessages => 8,
                    Query::Alive => 9,
                    Query::ItemMatches => 10,
                    Query::LookupMessage(id) => {
                        out.id = id;
                        11
                    }
                };
            }
            Action::SetKnown => out.kind = 2,
            Action::CreateAll { known } => {
                out.kind = 3;
                out.known = known as u8;
            }
            Action::DropAll => out.kind = 4,
            Action::ClearList => out.kind = 5,
            Action::SetListCount(count) => {
                out.kind = 6;
                out.count = count;
            }
            Action::Insert(id) => {
                out.kind = 7;
                out.id = id;
            }
            Action::Erase(id) => {
                out.kind = 8;
                out.id = id;
            }
            Action::LogClamp => out.kind = 9,
            Action::HasChanged(value) => {
                out.kind = 10;
                out.result = value as u8;
            }
            Action::Notify => out.kind = 11,
            Action::BindSlice => out.kind = 12,
            Action::AddMessage(index) => {
                out.kind = 13;
                out.index = index;
            }
            Action::SetPollVote => out.kind = 14,
            Action::InsertCurrentItem => out.kind = 15,
            Action::AddToUnreadThings => out.kind = 16,
            Action::RequestMessage(id) => {
                out.kind = 17;
                out.id = id;
            }
        }
        out
    }
    /// Create a frame from a copied command, returning null on invalid input.
    ///
    /// # Safety
    /// A non-null command must be a live, initialized, aligned single allocation.
    /// The caller ensures provenance, lifetime and synchronization.
    #[unsafe(no_mangle)]
    pub unsafe extern "C" fn tg_unread_flow_new(
        command: *const TgUnreadFlowCommand,
    ) -> *mut TgUnreadFlow {
        super::guarded(|| {
            if span(command).is_none() {
                return ptr::null_mut();
            }
            // SAFETY: shape was checked; caller guarantees a live readable record.
            let c = unsafe { *command };
            if c.reserved != [0; 8] {
                return ptr::null_mut();
            }
            let thing = match c.thing {
                0 => Thing::Mentions,
                1 => Thing::Reactions,
                2 => Thing::PollVotes,
                _ => return ptr::null_mut(),
            };
            let cmd = match c.kind {
                0 => Command::SetCount(c.value),
                1 => Command::Add {
                    id: c.id,
                    new: c.flag != 0,
                },
                2 => Command::Erase(c.id),
                3 => Command::Clear,
                4 => Command::AddSlice {
                    already_loaded: c.value,
                },
                5 => Command::CheckAdd {
                    id: c.id,
                    resolved: c.flag != 0,
                },
                _ => return ptr::null_mut(),
            };
            match Frame::new(thing, c.known != 0, cmd) {
                Ok(frame) => Box::into_raw(Box::new(TgUnreadFlow { frame })),
                Err(_) => ptr::null_mut(),
            }
        })
    }
    /// Destroy a frame; null is a no-op.
    ///
    /// # Safety
    /// Non-null handle must be a live, uniquely owned allocation from new, freed once;
    /// caller guarantees provenance and exclusive synchronization.
    #[unsafe(no_mangle)]
    pub unsafe extern "C" fn tg_unread_flow_free(frame: *mut TgUnreadFlow) {
        if frame.is_null() {
            return;
        }
        super::guarded(|| {
            if span(frame).is_none() {
                std::process::abort();
            }
            // SAFETY: caller transfers the matching live Box exactly once.
            drop(unsafe { Box::from_raw(frame) });
        });
    }
    /// Obtain the next action. Errors leave output unchanged.
    ///
    /// # Safety
    /// Handle and output must be live aligned single allocations, disjoint and
    /// exclusively accessible; caller guarantees provenance, lifetime and synchronization.
    #[unsafe(no_mangle)]
    pub unsafe extern "C" fn tg_unread_flow_next(
        frame: *mut TgUnreadFlow,
        output: *mut TgUnreadFlowAction,
    ) -> u8 {
        super::guarded(|| {
            if !disjoint(frame, output) {
                return 255;
            }
            // SAFETY: shape/disjointness checked, caller guarantees both allocations and exclusivity.
            let f = unsafe { &mut *frame };
            match f.frame.next_action() {
                Ok(action) => {
                    let value = wire(action, f.frame.thing());
                    // SAFETY: caller guarantees a writable output, disjoint from frame.
                    unsafe { output.write(value) };
                    0
                }
                Err(Error::Domain) => 2,
                Err(Error::Response) => 255,
            }
        })
    }
    /// Resume a pending action using a copied response.
    ///
    /// # Safety
    /// Handle and response must be live aligned single allocations, disjoint;
    /// caller guarantees provenance, lifetime and exclusive handle synchronization.
    #[unsafe(no_mangle)]
    pub unsafe extern "C" fn tg_unread_flow_resume(
        frame: *mut TgUnreadFlow,
        response: *const TgUnreadFlowResponse,
    ) -> u8 {
        super::guarded(|| {
            if !disjoint(frame, response) {
                return 255;
            }
            // SAFETY: caller guarantees readable initialized response; shape and disjointness checked.
            let r = unsafe { *response };
            if r.reserved != [0; 2] {
                return 255;
            }
            let value = match r.kind {
                0 => Response::Unit,
                1 => Response::Bool(r.boolean != 0),
                2 => Response::List(ListInfo {
                    count: r.count,
                    loaded: r.loaded,
                    max: r.max,
                }),
                3 => Response::Counts(r.counts),
                4 => Response::Count(r.count),
                5 => Response::Length(r.length),
                _ => return 255,
            };
            // SAFETY: caller guarantees a live exclusively accessible handle; shape and disjointness checked.
            let f = unsafe { &mut *frame };
            match f.frame.resume(value) {
                Ok(()) => 0,
                Err(Error::Domain) => 2,
                Err(Error::Response) => 255,
            }
        })
    }
}
