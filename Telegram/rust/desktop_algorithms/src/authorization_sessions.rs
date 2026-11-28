use std::collections::HashSet;
use std::ffi::c_void;
use std::slice;

#[repr(C)]
#[derive(Clone, Copy)]
pub struct Utf16 {
    data: *const u16,
    size: usize,
}

// The bridge borrows initialized storage for each synchronous call. Empty
// vectors may supply null pointers.
unsafe fn view<'a, T>(data: *const T, size: usize) -> &'a [T] {
    if size == 0 {
        &[]
    } else {
        unsafe { slice::from_raw_parts(data, size) }
    }
}

#[repr(C)]
pub struct Session {
    hash: u64,
    flags: u32,
    api_id: i32,
    active: i32,
    created: i32,
    version: Utf16,
}

#[repr(u8)]
#[derive(Clone, Copy, PartialEq, Eq)]
pub enum Client {
    Other,
    Desktop,
    GitHub,
}

#[repr(C)]
pub struct Entry {
    hash: u64,
    active: i32,
    client: Client,
    incomplete: bool,
    calls_disabled: bool,
    version: Version,
}

#[no_mangle]
pub unsafe extern "C" fn td_authorization_entries(
    sessions: *const Session,
    size: usize,
    entries: *mut Entry,
) {
    for (index, session) in unsafe { view(sessions, size) }.iter().enumerate() {
        let client = match session.api_id {
            17349 => Client::GitHub,
            2040 | 611335 => Client::Desktop,
            _ => Client::Other,
        };
        let entry = Entry {
            hash: if session.flags & 1 != 0 {
                0
            } else {
                session.hash
            },
            active: if session.active != 0 {
                session.active
            } else {
                session.created
            },
            client,
            version: unsafe { parse_version(client, session.version) },
            incomplete: session.flags & (1 << 2) != 0,
            calls_disabled: session.flags & (1 << 4) != 0,
        };
        unsafe { entries.add(index).write(entry) };
    }
}

#[repr(C)]
pub struct Version {
    value: i32,
    format_desktop: bool,
    offset: usize,
}

unsafe fn parse_version(client: Client, version: Utf16) -> Version {
    let units = unsafe { view(version.data, version.size) };
    let mut result = Version {
        value: 0,
        format_desktop: false,
        offset: 0,
    };
    if client == Client::Other {
        result.offset = units
            .iter()
            .position(|&unit| unit == u16::from(b'('))
            .unwrap_or(0);
    } else if units.len() <= 11 && units.iter().all(|&unit| unit <= 127) {
        let mut ascii = [0; 11];
        for (byte, &unit) in ascii.iter_mut().zip(units) {
            *byte = unit as u8;
        }
        if let Some(value) = std::str::from_utf8(&ascii[..units.len()])
            .ok()
            .and_then(|text| text.parse::<i32>().ok())
        {
            if value.to_string().as_bytes() == &ascii[..units.len()] {
                result.value = value;
                result.format_desktop = true;
            }
        }
    }
    result
}

#[repr(C)]
pub struct Review {
    hash: u64,
    bot_id: u64,
    bot_access_hash: u64,
    date: i32,
    unconfirmed: bool,
    device: Utf16,
    location: Utf16,
    bot_name: Utf16,
}

impl Review {
    fn session_key(&self) -> (u64, u64, i32, bool, &[u16], &[u16], &[u16]) {
        // Views are tied to the row and live only during reconciliation.
        unsafe {
            (
                self.hash,
                self.bot_access_hash,
                self.date,
                self.unconfirmed,
                view(self.device.data, self.device.size),
                view(self.location.data, self.location.size),
                view(self.bot_name.data, self.bot_name.size),
            )
        }
    }
}

#[no_mangle]
pub unsafe extern "C" fn td_authorization_reconcile(
    current: *const Review,
    current_size: usize,
    snapshot: *const Review,
    snapshot_size: usize,
    pending: *const u64,
    pending_size: usize,
    bots: bool,
    remove: *mut u8,
) {
    let current = unsafe { view(current, current_size) };
    let snapshot = unsafe { view(snapshot, snapshot_size) };
    let pending: HashSet<_> = unsafe { view(pending, pending_size) }
        .iter()
        .copied()
        .collect();
    if bots {
        let before: HashSet<_> = snapshot.iter().map(|row| (row.bot_id, row.date)).collect();
        for (index, row) in current.iter().enumerate() {
            let resolved = row.bot_id != 0
                && before.contains(&(row.bot_id, row.date))
                && !pending.contains(&row.bot_id);
            unsafe { remove.add(index).write(u8::from(resolved)) };
        }
    } else {
        let before: HashSet<_> = snapshot
            .iter()
            .filter(|row| row.bot_id == 0)
            .map(Review::session_key)
            .collect();
        for (index, row) in current.iter().enumerate() {
            let resolved = row.bot_id == 0
                && before.contains(&row.session_key())
                && !pending.contains(&row.hash);
            unsafe { remove.add(index).write(u8::from(resolved)) };
        }
    }
}

#[repr(C)]
pub struct UpdateKey {
    hash: u64,
    bot_id: u64,
    date: i32,
    unconfirmed: bool,
}

#[repr(u8)]
enum Action {
    Ignore,
    Keep,
    Append,
    Erase,
    Replace,
}

#[repr(C)]
pub struct Change {
    index: usize,
    action: Action,
}

#[no_mangle]
pub unsafe extern "C" fn td_authorization_apply(
    current: *const UpdateKey,
    size: usize,
    update: UpdateKey,
    reviewed: *const i32,
) -> Change {
    if update.unconfirmed && unsafe { reviewed.as_ref() }.is_some_and(|date| update.date <= *date) {
        return Change {
            index: size,
            action: Action::Ignore,
        };
    }
    let current = unsafe { view(current, size) };
    let Some(index) = current
        .iter()
        .position(|row| row.hash == update.hash && row.bot_id == update.bot_id)
    else {
        return Change {
            index: size,
            action: if update.unconfirmed {
                Action::Append
            } else {
                Action::Keep
            },
        };
    };
    let action = if !update.unconfirmed {
        Action::Erase
    } else if update.date >= current[index].date {
        Action::Replace
    } else {
        Action::Keep
    };
    Change { index, action }
}

#[no_mangle]
pub unsafe extern "C" fn td_authorization_try_sort(
    times: *const i32,
    split: usize,
    size: usize,
    order: *mut usize,
) -> bool {
    let times = unsafe { view(times, size) };
    if times.is_empty() {
        return true;
    }
    for index in 0..size {
        unsafe { order.add(index).write(index) };
    }
    let order = unsafe { slice::from_raw_parts_mut(order, size) };
    let (complete, incomplete) = order.split_at_mut(split);
    for group in [complete, incomplete] {
        group.sort_unstable_by(|&a, &b| times[b].cmp(&times[a]));
        if group
            .windows(2)
            .any(|pair| times[pair[0]] == times[pair[1]])
        {
            return false;
        }
    }
    true
}

#[no_mangle]
pub extern "C" fn td_authorization_update_ttl(
    context: *mut c_void,
    days: i32,
    cancel: extern "C" fn(*mut c_void),
    send: extern "C" fn(*mut c_void, i32),
    publish: extern "C" fn(*mut c_void, i32),
) {
    cancel(context);
    send(context, days);
    publish(context, days);
}
