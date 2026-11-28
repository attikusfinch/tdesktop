/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
const MUTE: u32 = 1;
const SILENT: u32 = 2;
const SOUND: u32 = 4;
const UNKNOWN: u32 = 8;
const SILENT_VALUE: u32 = 16;
const MUTE_PRESENT: u32 = 1;
const PREVIEWS_STATE: u32 = 3 << 1;
const SILENT_STATE: u32 = 3 << 3;
const STORIES_STATE: u32 = 3 << 5;
const MAX_DELAY: i64 = 24 * 3600 * 1000;

#[repr(C)]
pub struct Layer {
    until: i32,
    flags: u32,
}

#[repr(C)]
pub struct Resolution {
    delay: i32,
    unknown: u32,
    sound_layer: u32,
    flags: u32,
}

const _: [(); 8] = [(); std::mem::size_of::<Layer>()];
const _: [(); 16] = [(); std::mem::size_of::<Resolution>()];
const _: [(); 4] = [(); std::mem::align_of::<Layer>()];
const _: [(); 4] = [(); std::mem::align_of::<Resolution>()];

#[no_mangle]
pub unsafe extern "C" fn tdesktop_notify_resolve(
    layers: *const Layer,
    now: i32,
    self_peer: bool,
) -> Resolution {
    // The native bridge passes four initialized layers in precedence order.
    let layers = unsafe { &*layers.cast::<[Layer; 4]>() };
    let mut result = Resolution {
        delay: -1,
        unknown: 0,
        sound_layer: 4,
        flags: MUTE,
    };
    let mut unresolved = MUTE | SILENT | SOUND;
    for (index, layer) in layers.iter().enumerate() {
        if layer.flags & UNKNOWN != 0 {
            result.unknown |= unresolved;
        }
        unresolved &= !layer.flags;
        if result.delay < 0 && layer.flags & MUTE != 0 {
            let seconds = i64::from(layer.until) - i64::from(now);
            result.delay = if seconds > 0 {
                (seconds * 1000).min(MAX_DELAY) as i32
            } else {
                result.flags &= !MUTE;
                MAX_DELAY as i32
            };
        }
        if result.flags & SILENT == 0 && layer.flags & SILENT != 0 {
            result.flags |= SILENT | (layer.flags & SILENT_VALUE);
        }
        if result.sound_layer == 4 && layer.flags & SOUND != 0 && !(self_peer && index == 1) {
            result.sound_layer = index as u32;
        }
    }
    result
}

#[no_mangle]
pub extern "C" fn tdesktop_notify_mute_until(
    now: i32,
    period: i32,
    forever: bool,
    unmute: bool,
) -> i32 {
    if forever {
        i32::MAX
    } else if period > 0 {
        (i64::from(now) + i64::from(period)).min(i64::from(i32::MAX)) as i32
    } else if unmute {
        0
    } else {
        -1
    }
}

#[no_mangle]
pub extern "C" fn tdesktop_notify_default_type(user: bool, group: bool) -> u32 {
    if user {
        0
    } else if group {
        1
    } else {
        2
    }
}

#[no_mangle]
pub extern "C" fn tdesktop_notify_default_affects(peer_flags: u32, default_flags: u32) -> bool {
    peer_flags & UNKNOWN == 0 && default_flags & !peer_flags & (MUTE | SILENT | SOUND) != 0
}

#[no_mangle]
pub extern "C" fn tdesktop_notify_update_fields(
    old_mute: i32,
    new_mute: i32,
    old_flags: u32,
    new_flags: u32,
    same_sound: bool,
    has_sound: bool,
    replace: bool,
) -> u32 {
    let mute = replace || new_flags & MUTE_PRESENT != 0;
    let sound = replace || has_sound;
    let previews = replace;
    let silent = replace || new_flags & SILENT_STATE != 0;
    let stories = replace || new_flags & STORIES_STATE != 0;
    let changed_flags = old_flags ^ new_flags;
    let changed = (mute && (changed_flags & MUTE_PRESENT != 0 || old_mute != new_mute))
        || (sound && !same_sound)
        || (previews && changed_flags & PREVIEWS_STATE != 0)
        || (silent && changed_flags & SILENT_STATE != 0)
        || (stories && changed_flags & STORIES_STATE != 0);
    if changed {
        u32::from(mute)
            | (u32::from(sound) << 1)
            | (u32::from(previews) << 2)
            | (u32::from(silent) << 3)
            | (u32::from(stories) << 4)
    } else {
        0
    }
}
