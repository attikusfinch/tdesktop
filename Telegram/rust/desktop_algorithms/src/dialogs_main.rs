/* Telegram Desktop Rust migration, GPL-3.0-or-later.
 * dialogs/dialogs_main_list.{h,cpp} at e8b22f48c1ba4900473b6982842e97a05c58ce2b.
 * Original notices: https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL */
//! Numeric unread ownership only; native lifetimes and notifications remain external.

#[derive(Clone, Copy, Debug, Eq, PartialEq)]
pub struct Snapshot {
    pub local: UnreadState,
    pub cloud: UnreadState,
    pub loaded: bool,
    pub all_are_muted: bool,
    pub cloud_list_size: i32,
}

#[derive(Clone, Copy, Debug, Eq, PartialEq)]
pub struct ChangePolicy {
    pub apply: bool,
    pub notify: bool,
    pub update_cloud: bool,
}

#[derive(Clone, Copy, Debug, Eq, PartialEq)]
pub struct ArithmeticOverflow;

#[derive(Clone, Debug)]
pub struct MainListUnread {
    local: UnreadState,
    cloud: UnreadState,
    loaded: bool,
    all_are_muted: bool,
    cloud_list_size: i32,
}

impl Default for MainListUnread {
    fn default() -> Self {
        Self {
            local: UnreadState {
                known: true,
                ..UnreadState::default()
            },
            cloud: UnreadState::default(),
            loaded: false,
            all_are_muted: false,
            cloud_list_size: 0,
        }
    }
}

fn finalize(state: &mut UnreadState) {
    state.messages_muted = state.messages;
    state.chats_muted = state.chats;
    state.marks = 0;
    state.marks_muted = 0;
}

impl MainListUnread {
    /// Native memberwise move assignment copies counts before reactive members.
    /// Its later tail phase reads the source again after native callbacks.
    pub fn copy_counts_from(&mut self, source: &Self) {
        self.local = source.local;
        self.cloud = source.cloud;
    }
    /// Preserves the original tail-field position in native move assignment.
    pub fn copy_tail_from(&mut self, source: &Self) {
        self.cloud_list_size = source.cloud_list_size;
        self.loaded = source.loaded;
        self.all_are_muted = source.all_are_muted;
    }
    pub fn new() -> Self {
        Self::default()
    }
    pub fn snapshot(&self) -> Snapshot {
        Snapshot {
            local: self.local,
            cloud: self.cloud,
            loaded: self.loaded,
            all_are_muted: self.all_are_muted,
            cloud_list_size: self.cloud_list_size,
        }
    }
    pub fn loaded(&self) -> bool {
        self.loaded
    }
    pub fn all_are_muted(&self) -> bool {
        self.all_are_muted
    }
    pub fn cloud_unread_known(&self) -> bool {
        self.cloud.known
    }
    pub fn set_loaded(&mut self, value: bool) -> bool {
        let changed = self.loaded != value;
        self.loaded = value;
        changed
    }
    pub fn set_all_are_muted(&mut self, value: bool) -> bool {
        let changed = self.all_are_muted != value;
        self.all_are_muted = value;
        changed
    }
    pub fn set_cloud_list_size(&mut self, value: i32) -> bool {
        let changed = self.cloud_list_size != value;
        self.cloud_list_size = value;
        changed
    }
    pub fn clear(&mut self) {
        self.local = UnreadState {
            known: true,
            ..UnreadState::default()
        };
        self.cloud = self.local;
        self.cloud_list_size = 0;
    }
    pub fn full_size(&self, indexed_size: i32) -> i32 {
        indexed_size.max(if self.loaded { 0 } else { self.cloud_list_size })
    }
    pub fn unread_state(&self) -> UnreadState {
        let use_cloud = self.cloud.known && !self.loaded;
        let mut result = if use_cloud { self.cloud } else { self.local };
        if use_cloud {
            result.marks = self.local.marks;
            result.marks_muted = self.local.marks_muted;
        }
        if self.all_are_muted {
            result.messages_muted = result.messages;
            result.chats_muted = result.chats;
            result.marks_muted = result.marks;
        }
        result
    }
    pub fn state_change_policy(&self, was: UnreadState, now: UnreadState) -> ChangePolicy {
        ChangePolicy {
            apply: true,
            notify: !self.cloud.known || self.loaded || was.known,
            update_cloud: self.cloud.known && was.known && now.known,
        }
    }
    pub fn entry_change_policy(&self, state: UnreadState) -> ChangePolicy {
        let apply = state.messages != 0
            || state.chats != 0
            || state.marks != 0
            || state.mentions != 0
            || state.reactions != 0;
        ChangePolicy {
            apply,
            notify: apply && (!self.cloud.known || self.loaded || state.known),
            update_cloud: apply && self.cloud.known && state.known,
        }
    }
    pub fn unread_state_changed(
        &mut self,
        was: UnreadState,
        now: UnreadState,
    ) -> Result<(), ArithmeticOverflow> {
        let policy = self.state_change_policy(was, now);
        let delta = now.checked_sub(was).ok_or(ArithmeticOverflow)?;
        let local = self.local.checked_add(delta).ok_or(ArithmeticOverflow)?;
        let cloud = if policy.update_cloud {
            // C++ evaluates the delta again in this branch.
            let delta = now.checked_sub(was).ok_or(ArithmeticOverflow)?;
            let mut cloud = self.cloud.checked_add(delta).ok_or(ArithmeticOverflow)?;
            finalize(&mut cloud);
            cloud
        } else {
            self.cloud
        };
        self.local = local;
        self.cloud = cloud;
        Ok(())
    }
    pub fn unread_entry_changed(
        &mut self,
        state: UnreadState,
        added: bool,
    ) -> Result<bool, ArithmeticOverflow> {
        let policy = self.entry_change_policy(state);
        if !policy.apply {
            return Ok(false);
        }
        let combine = if added {
            UnreadState::checked_add
        } else {
            UnreadState::checked_sub
        };
        let local = combine(self.local, state).ok_or(ArithmeticOverflow)?;
        let cloud = if policy.update_cloud {
            let mut cloud = combine(self.cloud, state).ok_or(ArithmeticOverflow)?;
            finalize(&mut cloud);
            cloud
        } else {
            self.cloud
        };
        self.local = local;
        self.cloud = cloud;
        Ok(true)
    }
    pub fn update_cloud_unread(
        &mut self,
        muted_messages: i32,
        unmuted_messages: i32,
        muted_peers: i32,
        unmuted_peers: i32,
    ) -> Result<(), ArithmeticOverflow> {
        let messages = muted_messages
            .checked_add(unmuted_messages)
            .ok_or(ArithmeticOverflow)?;
        let chats = muted_peers
            .checked_add(unmuted_peers)
            .ok_or(ArithmeticOverflow)?;
        let mut cloud = self.cloud;
        cloud.messages = messages;
        cloud.chats = chats;
        finalize(&mut cloud);
        cloud.known = true;
        self.cloud = cloud;
        Ok(())
    }
}

#[derive(Clone, Copy, Debug, Default, Eq, PartialEq)]
pub struct UnreadState {
    pub messages: i32,
    pub messages_muted: i32,
    pub chats: i32,
    pub chats_muted: i32,
    pub marks: i32,
    pub marks_muted: i32,
    pub reactions: i32,
    pub reactions_muted: i32,
    pub mentions: i32,
    pub polls: i32,
    pub polls_muted: i32,
    pub known: bool,
}

impl UnreadState {
    fn combine(self, rhs: Self, op: fn(i32, i32) -> Option<i32>) -> Option<Self> {
        Some(Self {
            messages: op(self.messages, rhs.messages)?,
            messages_muted: op(self.messages_muted, rhs.messages_muted)?,
            chats: op(self.chats, rhs.chats)?,
            chats_muted: op(self.chats_muted, rhs.chats_muted)?,
            marks: op(self.marks, rhs.marks)?,
            marks_muted: op(self.marks_muted, rhs.marks_muted)?,
            reactions: op(self.reactions, rhs.reactions)?,
            reactions_muted: op(self.reactions_muted, rhs.reactions_muted)?,
            mentions: op(self.mentions, rhs.mentions)?,
            polls: op(self.polls, rhs.polls)?,
            polls_muted: op(self.polls_muted, rhs.polls_muted)?,
            known: self.known,
        })
    }

    pub fn checked_add(self, rhs: Self) -> Option<Self> {
        self.combine(rhs, i32::checked_add)
    }

    pub fn checked_sub(self, rhs: Self) -> Option<Self> {
        self.combine(rhs, i32::checked_sub)
    }
}

use std::{
    mem::{align_of, size_of},
    panic::{catch_unwind, AssertUnwindSafe},
};
#[repr(C)]
#[derive(Clone, Copy, Debug, Default, PartialEq, Eq)]
pub struct TgMainListUnreadState {
    pub counters: [i32; 11],
    pub known: u8,
    pub reserved: [u8; 3],
}

pub struct TgMainList(MainListUnread);
#[repr(C)]
#[derive(Clone, Copy, Default)]
pub struct TgMainListCommand {
    pub a: TgMainListUnreadState,
    pub b: TgMainListUnreadState,
    pub values: [i32; 4],
    pub operation: u8,
    pub flag: u8,
    pub reserved: [u8; 2],
}
#[repr(C)]
#[derive(Clone, Copy, Debug, Default, PartialEq, Eq)]
pub struct TgMainListPolicy {
    pub apply: u8,
    pub notify: u8,
    pub update_cloud: u8,
    pub reserved: u8,
}
#[repr(C)]
#[derive(Clone, Copy, Debug, Default, PartialEq, Eq)]
pub struct TgMainListSnapshot {
    pub local: TgMainListUnreadState,
    pub cloud: TgMainListUnreadState,
    pub view: TgMainListUnreadState,
    pub cloud_list_size: i32,
    pub loaded: u8,
    pub all_are_muted: u8,
    pub reserved: [u8; 2],
}
fn guard<T>(f: impl FnOnce() -> T) -> T {
    catch_unwind(AssertUnwindSafe(f)).unwrap_or_else(|_| std::process::abort())
}
fn span<T>(p: *const T) -> Option<(usize, usize)> {
    let s = p as usize;
    if p.is_null() || !s.is_multiple_of(align_of::<T>()) {
        return None;
    }
    Some((s, s.checked_add(size_of::<T>())?))
}
fn separate<T, U>(a: *const T, b: *const U) -> bool {
    match (span(a), span(b)) {
        (Some(a), Some(b)) => a.1 <= b.0 || b.1 <= a.0,
        _ => false,
    }
}
fn valid(c: TgMainListCommand) -> bool {
    c.operation <= 6 && c.reserved == [0; 2] && c.a.reserved == [0; 3] && c.b.reserved == [0; 3]
}
fn decode(i: TgMainListUnreadState) -> UnreadState {
    let [messages, messages_muted, chats, chats_muted, marks, marks_muted, reactions, reactions_muted, mentions, polls, polls_muted] =
        i.counters;
    UnreadState {
        messages,
        messages_muted,
        chats,
        chats_muted,
        marks,
        marks_muted,
        reactions,
        reactions_muted,
        mentions,
        polls,
        polls_muted,
        known: i.known != 0,
    }
}
fn encode(i: UnreadState) -> TgMainListUnreadState {
    TgMainListUnreadState {
        counters: [
            i.messages,
            i.messages_muted,
            i.chats,
            i.chats_muted,
            i.marks,
            i.marks_muted,
            i.reactions,
            i.reactions_muted,
            i.mentions,
            i.polls,
            i.polls_muted,
        ],
        known: u8::from(i.known),
        reserved: [0; 3],
    }
}

#[unsafe(no_mangle)]
pub extern "C" fn tg_main_list_new() -> *mut TgMainList {
    guard(|| Box::into_raw(Box::new(TgMainList(MainListUnread::new()))))
}

/// Copies one phase of the original memberwise native move assignment.
/// # Safety
/// Both handles are live and synchronized. Distinct handles have disjoint
/// allocations; target is exclusive and source shared. Same handle is allowed.
#[unsafe(no_mangle)]
pub unsafe extern "C" fn tg_main_list_copy_part(
    p: *mut TgMainList,
    source: *const TgMainList,
    part: u8,
) -> u8 {
    guard(|| {
        if span(p).is_none() || span(source).is_none() || part > 1 {
            return 255;
        }
        if std::ptr::eq(p.cast_const(), source) {
            return 0;
        }
        if !separate(p, source) {
            return 255;
        }
        // SAFETY: geometry/disjointness checked; caller guarantees distinct live
        // synchronized handles, target exclusive and source shared.
        let (target, source) = unsafe { (&mut (*p).0, &(*source).0) };
        if part == 0 {
            target.copy_counts_from(source);
        } else {
            target.copy_tail_from(source);
        }
        0
    })
}
/// Clones an independent numeric owner.
/// # Safety
/// Handle must be live and shared-readable, with no concurrent mutation/free.
#[unsafe(no_mangle)]
pub unsafe extern "C" fn tg_main_list_clone(p: *const TgMainList) -> *mut TgMainList {
    guard(|| {
        if span(p).is_none() {
            return std::ptr::null_mut();
        }
        // SAFETY: shape checked; caller guarantees live shared owner.
        let value = unsafe { (&*p).0.clone() };
        Box::into_raw(Box::new(TgMainList(value)))
    })
}
/// Releases a Rust-owned allocation exactly once; null is ignored.
/// # Safety
/// Non-null handle must be live from new/clone and exclusively owned.
#[unsafe(no_mangle)]
pub unsafe extern "C" fn tg_main_list_free(p: *mut TgMainList) {
    guard(|| {
        if p.is_null() {
            return;
        }
        if span(p).is_none() {
            std::process::abort();
        }
        // SAFETY: caller transfers the live constructor allocation exactly once.
        unsafe {
            drop(Box::from_raw(p));
        }
    })
}
/// Reads an initialized, copied snapshot and view.
/// # Safety
/// Owner must be live/shared; output initialized writable aligned storage,
/// disjoint from owner, exclusively accessed. Caller guarantees synchronization.
#[unsafe(no_mangle)]
pub unsafe extern "C" fn tg_main_list_snapshot(
    p: *const TgMainList,
    out: *mut TgMainListSnapshot,
) -> u8 {
    guard(|| {
        if !separate(p, out) {
            return 255;
        }
        // SAFETY: geometry checked; caller guarantees live owner, shared access.
        let owner = unsafe { &(*p).0 };
        let s = owner.snapshot();
        let result = TgMainListSnapshot {
            local: encode(s.local),
            cloud: encode(s.cloud),
            view: encode(owner.unread_state()),
            cloud_list_size: s.cloud_list_size,
            loaded: u8::from(s.loaded),
            all_are_muted: u8::from(s.all_are_muted),
            reserved: [0; 2],
        };
        // SAFETY: checked disjoint output, caller guarantees exclusive writable allocation.
        unsafe {
            out.write(result);
        }
        0
    })
}
/// Calculates the derived list size without retaining native list state.
/// # Safety
/// Owner is live/shared; output live aligned exclusively writable and disjoint.
#[unsafe(no_mangle)]
pub unsafe extern "C" fn tg_main_list_full_size(
    p: *const TgMainList,
    indexed: i32,
    out: *mut i32,
) -> u8 {
    guard(|| {
        if !separate(p, out) {
            return 255;
        }
        // SAFETY: geometry checked; caller guarantees live shared owner.
        let result = unsafe { (&*p).0.full_size(indexed) };
        // SAFETY: checked disjoint output with caller-guaranteed writable allocation.
        unsafe {
            out.write(result);
        }
        0
    })
}
/// Queries notification policy before the native notifier captures WAS.
/// # Safety
/// All records and live owner must be aligned, initialized and pairwise disjoint;
/// output is exclusively writable, inputs shared, with no concurrent mutation.
#[unsafe(no_mangle)]
pub unsafe extern "C" fn tg_main_list_policy(
    p: *const TgMainList,
    c: *const TgMainListCommand,
    out: *mut TgMainListPolicy,
) -> u8 {
    guard(|| {
        if !separate(p, c) || !separate(p, out) || !separate(c, out) {
            return 255;
        }
        // SAFETY: shapes/disjointness checked; caller guarantees live initialized records.
        let (owner, c) = unsafe { (&(*p).0, c.read()) };
        if !valid(c) {
            return 255;
        }
        let r = match c.operation {
            4 => owner.state_change_policy(decode(c.a), decode(c.b)),
            5 => owner.entry_change_policy(decode(c.a)),
            _ => return 255,
        };
        // SAFETY: checked disjoint output with exclusive caller storage.
        unsafe {
            out.write(TgMainListPolicy {
                apply: u8::from(r.apply),
                notify: u8::from(r.notify),
                update_cloud: u8::from(r.update_cloud),
                reserved: 0,
            });
        }
        0
    })
}
/// Applies a single callback-free transaction.
/// # Safety
/// Owner is live/exclusively accessed. Command/output are initialized aligned live
/// allocations pairwise disjoint from each other and owner; output writable.
#[unsafe(no_mangle)]
pub unsafe extern "C" fn tg_main_list_apply(
    p: *mut TgMainList,
    c: *const TgMainListCommand,
    out: *mut u8,
) -> u8 {
    guard(|| {
        if !separate(p, c) || !separate(p, out) || !separate(c, out) {
            return 255;
        }
        // SAFETY: checked input geometry; caller guarantees initialized live command.
        let c = unsafe { c.read() };
        if !valid(c) {
            return 255;
        }
        // SAFETY: shape/disjointness checked; caller guarantees exclusive live owner.
        let owner = unsafe { &mut (*p).0 };
        let result = match c.operation {
            0 => Ok(owner.set_loaded(c.flag != 0)),
            1 => Ok(owner.set_all_are_muted(c.flag != 0)),
            2 => Ok(owner.set_cloud_list_size(c.values[0])),
            3 => {
                owner.clear();
                Ok(true)
            }
            4 => owner
                .unread_state_changed(decode(c.a), decode(c.b))
                .map(|()| true),
            5 => owner.unread_entry_changed(decode(c.a), c.flag != 0),
            6 => owner
                .update_cloud_unread(c.values[0], c.values[1], c.values[2], c.values[3])
                .map(|()| true),
            _ => unreachable!(),
        };
        let Ok(changed) = result else {
            return 2;
        };
        // SAFETY: output disjointness checked; caller guarantees exclusive writable byte.
        unsafe {
            out.write(u8::from(changed));
        }
        0
    })
}
