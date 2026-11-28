use std::collections::{HashMap, HashSet};

const ALL: usize = 0;
const READ: usize = 1;

#[repr(C)]
#[derive(Clone, Copy, Default)]
pub struct Entry {
    peer: u64,
    reaction: usize,
}

#[repr(C)]
pub struct Page {
    reaction: usize,
    limit: i32,
}

#[derive(Clone)]
pub struct Participants {
    shown: usize,
    all: Vec<Entry>,
    filtered: Vec<Entry>,
    ids: HashMap<(u64, usize), u64>,
}

impl Participants {
    fn visible_cache(&self) -> &[Entry] {
        match self.shown {
            ALL => &self.all,
            READ => &[],
            _ => &self.filtered,
        }
    }

    fn select(&mut self, reaction: usize) -> bool {
        self.shown = reaction;
        match reaction {
            READ => {}
            ALL => self.filtered.clear(),
            _ => {
                self.filtered = self
                    .all
                    .iter()
                    .copied()
                    .filter(|entry| entry.reaction == reaction)
                    .collect();
            }
        }
        reaction > READ
    }

    fn page(&self, more: bool, pending: bool, all_offset: bool, filtered_offset: bool) -> Page {
        let shown_offset = if self.shown == ALL {
            all_offset
        } else {
            filtered_offset
        };
        let reaction = if self.shown == READ { ALL } else { self.shown };
        let offset = if reaction == ALL {
            all_offset
        } else {
            filtered_offset
        };
        let limit = if (more && (pending || !shown_offset))
            || (reaction == ALL && !offset && !self.all.is_empty())
        {
            0
        } else if offset {
            100
        } else {
            20
        };
        Page { reaction, limit }
    }
}

#[no_mangle]
pub extern "C" fn td_reaction_participants_new(shown: usize) -> *mut Participants {
    Box::into_raw(Box::new(Participants {
        shown,
        all: Vec::new(),
        filtered: Vec::new(),
        ids: HashMap::new(),
    }))
}

// State pointers are owned by the C++ controller and its saved state.
#[no_mangle]
pub extern "C" fn td_reaction_participants_clone(state: &Participants) -> *mut Participants {
    Box::into_raw(Box::new(state.clone()))
}

#[no_mangle]
pub unsafe extern "C" fn td_reaction_participants_drop(state: *mut Participants) {
    drop(Box::from_raw(state));
}

#[no_mangle]
pub extern "C" fn td_reaction_participants_shown(state: &Participants) -> usize {
    state.shown
}

#[no_mangle]
pub extern "C" fn td_reaction_participants_select(
    state: &mut Participants,
    reaction: usize,
) -> bool {
    state.select(reaction)
}

#[no_mangle]
pub extern "C" fn td_reaction_participants_cached_count(state: &Participants) -> usize {
    state.visible_cache().len()
}

#[no_mangle]
pub extern "C" fn td_reaction_participants_cached_row(state: &Participants, index: usize) -> Entry {
    let mut entry = state.visible_cache()[index];
    if state.shown != ALL {
        entry.reaction = state.shown;
    }
    entry
}

#[no_mangle]
pub extern "C" fn td_reaction_participants_restore_reaction(
    state: &Participants,
    peer: u64,
) -> usize {
    match state.shown {
        READ => ALL,
        ALL => state
            .all
            .iter()
            .find(|entry| entry.peer == peer)
            .map_or(ALL, |entry| entry.reaction),
        reaction => reaction,
    }
}

#[no_mangle]
pub extern "C" fn td_reaction_participants_id(
    state: &mut Participants,
    peer: u64,
    reaction: usize,
) -> u64 {
    let next = state.ids.len() as u64 + 1;
    *state.ids.entry((peer, reaction)).or_insert(next)
}

#[no_mangle]
pub extern "C" fn td_reaction_participants_page(
    state: &Participants,
    more: bool,
    pending: bool,
    all_offset: bool,
    filtered_offset: bool,
) -> Page {
    state.page(more, pending, all_offset, filtered_offset)
}

#[no_mangle]
pub extern "C" fn td_reaction_participants_apply(
    state: &mut Participants,
    requested: usize,
    entry: Entry,
    shown: bool,
    appended: bool,
) {
    // Hidden pages are cached in server order, including repeated entries.
    if shown && !appended {
        return;
    }
    if requested == ALL {
        state.all.push(entry);
    } else {
        state.filtered.push(entry);
    }
}

#[no_mangle]
pub extern "C" fn td_reaction_participants_remove(state: &mut Participants, peer: u64) -> bool {
    let before = state.all.len() + state.filtered.len();
    state.all.retain(|entry| entry.peer != peer);
    state.filtered.retain(|entry| entry.peer != peer);
    before != state.all.len() + state.filtered.len()
}

#[no_mangle]
pub extern "C" fn td_reaction_participants_default(
    selected_exists: bool,
    selected_empty: bool,
    has_read: bool,
) -> usize {
    if selected_exists && !selected_empty {
        2
    } else if has_read {
        READ
    } else {
        ALL
    }
}

// Read tabs precede the aggregate and are excluded from its count. Equal
// counts use the original C++ unstable sort on the original reaction order.
#[no_mangle]
pub unsafe extern "C" fn td_reaction_participants_tabs(
    counts: *const i32,
    read: *const u8,
    len: usize,
    order: *mut usize,
    total: &mut i32,
) -> bool {
    *total = 0;
    if len == 0 {
        return false;
    }
    let counts = std::slice::from_raw_parts(counts, len);
    let read = std::slice::from_raw_parts(read, len);
    let order = std::slice::from_raw_parts_mut(order, len);
    let (read_tabs, reactions): (Vec<_>, Vec<_>) = (0..len).partition(|&i| read[i] != 0);
    let mut seen = HashSet::new();
    let mut ties = false;
    for &i in &reactions {
        *total = total.wrapping_add(counts[i]);
        ties |= !seen.insert(counts[i]);
    }
    for (slot, index) in order.iter_mut().zip(read_tabs.into_iter().chain(reactions)) {
        *slot = index;
    }
    if !ties {
        let first = read.iter().filter(|&&flag| flag != 0).count();
        order[first..].sort_unstable_by_key(|&i| std::cmp::Reverse(counts[i]));
    }
    ties
}
