// This file is part of Telegram Desktop.
// License: https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL

use std::collections::HashSet;

#[repr(u8)]
pub enum Action {
    Skip,
    Apply,
    Wait,
}

#[repr(C)]
pub struct PageSizes {
    ssrcs: usize,
    peers: usize,
    take_all_ssrcs: bool,
    take_all_peers: bool,
}

#[repr(C)]
pub struct ParticipantState {
    last_active: i32,
    volume: i32,
    apply_volume_from_min: bool,
    muted_by_me: bool,
    only_min_loaded: bool,
    sounding: bool,
    speaking: bool,
    additional_sounding: bool,
    additional_speaking: bool,
}

#[repr(C)]
pub struct ParticipantFields {
    last_active: i32,
    volume: i32,
    has_last_active: bool,
    minimal: bool,
    volume_by_admin: bool,
    muted_by_me: bool,
    muted: bool,
    can_self_unmute: bool,
}

#[repr(C)]
pub struct ParticipantMerge {
    state: ParticipantState,
    can_self_unmute: bool,
}

#[repr(C)]
pub struct SoundStatus {
    sounding: bool,
    speaking: bool,
}

#[repr(C)]
pub struct ActiveStatus {
    finishes: i64,
    last_active: i32,
    apply: bool,
}

#[no_mangle]
pub extern "C" fn tdesktop_group_call_page_needed(
    saved: bool,
    pending: bool,
    loaded: bool,
) -> bool {
    saved || (!pending && !loaded)
}

#[no_mangle]
pub extern "C" fn tdesktop_group_call_extend_reload(
    received: isize,
    server_count: i32,
    current: usize,
) -> bool {
    received < server_count as isize && (received as usize) < current
}

#[no_mangle]
pub extern "C" fn tdesktop_group_call_unknown_page(
    ssrcs: usize,
    peers: usize,
    limit: usize,
) -> PageSizes {
    let used_ssrcs = ssrcs.min(limit);
    let available = limit - used_ssrcs;
    PageSizes {
        ssrcs: used_ssrcs,
        peers: peers.min(available),
        take_all_ssrcs: ssrcs < limit,
        take_all_peers: peers < available,
    }
}

#[no_mangle]
pub extern "C" fn tdesktop_group_call_full_count(
    local: i32,
    server: i32,
    loaded: bool,
    hidden: bool,
) -> i32 {
    if loaded && !hidden {
        local
    } else {
        local.max(server)
    }
}

#[no_mangle]
pub extern "C" fn tdesktop_group_call_count_after_update(
    count: i32,
    left: bool,
    joined: bool,
) -> i32 {
    if left {
        count - i32::from(count > 0)
    } else {
        count.wrapping_add(i32::from(joined))
    }
}

#[no_mangle]
pub extern "C" fn tdesktop_group_call_normalize_version(version: i32) -> i32 {
    if version == 0 {
        1
    } else {
        version
    }
}

#[no_mangle]
pub extern "C" fn tdesktop_group_call_dispatch(
    current: i32,
    version: i32,
    applying: bool,
    call: bool,
    incremented: bool,
) -> Action {
    let required = i64::from(version) - i64::from(!call && incremented);
    let initial_call = call && current == 0;
    let current = i64::from(current);
    if !applying && (initial_call || current == required) {
        Action::Apply
    } else if initial_call || current <= required {
        Action::Wait
    } else {
        Action::Skip
    }
}

#[no_mangle]
pub extern "C" fn tdesktop_group_call_queue_head(
    current: i32,
    version: i32,
    incremented: bool,
    initial: bool,
) -> Action {
    if version < current || (version == current && incremented && !initial) {
        Action::Skip
    } else if version == current || (incremented && i64::from(version) == i64::from(current) + 1) {
        Action::Apply
    } else {
        Action::Wait
    }
}

#[no_mangle]
pub extern "C" fn tdesktop_group_call_reload_stale(now: i64, last: i64) -> bool {
    last == 0 || now > last.wrapping_add(16_000)
}

#[no_mangle]
pub extern "C" fn tdesktop_group_call_merge_participant(
    fields: ParticipantFields,
    previous: ParticipantState,
    existing: bool,
) -> ParticipantMerge {
    let keep_min = existing && fields.minimal;
    let can_self_unmute = !fields.muted || fields.can_self_unmute;
    let keep_sound = existing && can_self_unmute;
    ParticipantMerge {
        state: ParticipantState {
            last_active: if fields.has_last_active {
                fields.last_active
            } else {
                previous.last_active
            },
            volume: if keep_min && !previous.apply_volume_from_min {
                previous.volume
            } else {
                fields.volume
            },
            apply_volume_from_min: if keep_min {
                previous.apply_volume_from_min
            } else {
                fields.minimal || fields.volume_by_admin
            },
            muted_by_me: if keep_min {
                previous.muted_by_me
            } else {
                fields.muted_by_me
            },
            only_min_loaded: fields.minimal && (!existing || previous.only_min_loaded),
            sounding: keep_sound && previous.sounding,
            speaking: keep_sound && previous.speaking,
            additional_sounding: keep_sound && previous.additional_sounding,
            additional_speaking: keep_sound && previous.additional_speaking,
        },
        can_self_unmute,
    }
}

#[no_mangle]
pub extern "C" fn tdesktop_group_call_sound_status(
    anything: i64,
    voice: i64,
    now: i64,
    keep: i64,
    can_self_unmute: bool,
) -> SoundStatus {
    let sounding = anything.wrapping_add(keep) >= now && can_self_unmute;
    SoundStatus {
        sounding,
        speaking: sounding && voice.wrapping_add(keep) >= now,
    }
}

#[no_mangle]
pub extern "C" fn tdesktop_group_call_active_status(
    anything: i64,
    now: i64,
    unix_now: i32,
    previous: i32,
) -> ActiveStatus {
    let elapsed = (now.wrapping_sub(anything) / 1000) as i32;
    let last_active = unix_now.wrapping_sub(elapsed);
    let finishes = anything.wrapping_add(6000);
    ActiveStatus {
        finishes,
        last_active,
        apply: last_active > previous && finishes > now,
    }
}

// C++ supplies existing_count and access_count initialized IDs and room for
// access_count outputs. Empty inputs may have null pointers.
#[no_mangle]
pub unsafe extern "C" fn tdesktop_group_call_stale_ids(
    access: *const u64,
    access_count: usize,
    existing: *const u64,
    existing_count: usize,
    stale: *mut u64,
) -> usize {
    let existing: HashSet<_> = (0..existing_count)
        .map(|i| unsafe { *existing.add(i) })
        .collect();
    let mut count = 0;
    for i in 0..access_count {
        let id = unsafe { *access.add(i) };
        if !existing.contains(&id) {
            unsafe { stale.add(count).write(id) };
            count += 1;
        }
    }
    count
}

// C++ supplies count initialized deadlines and room for count expiry flags.
#[no_mangle]
pub unsafe extern "C" fn tdesktop_group_call_expired_active(
    deadlines: *const i64,
    count: usize,
    now: i64,
    expired: *mut u8,
) -> i64 {
    let mut nearest = 0;
    for i in 0..count {
        let when = unsafe { *deadlines.add(i) };
        let due = now >= when;
        unsafe { expired.add(i).write(u8::from(due)) };
        if !due && (nearest == 0 || nearest > when) {
            nearest = when;
        }
    }
    nearest
}

// C++ supplies count initialized, writable deadlines.
#[no_mangle]
pub unsafe extern "C" fn tdesktop_group_call_cap_active(
    deadlines: *mut i64,
    count: usize,
    latest: i64,
) -> bool {
    let mut restart = true;
    for i in 0..count {
        let deadline = unsafe { &mut *deadlines.add(i) };
        restart &= *deadline > latest;
        *deadline = (*deadline).min(latest);
    }
    restart
}
