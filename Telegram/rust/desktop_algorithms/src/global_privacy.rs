// Bit positions from the pinned globalPrivacySettings and disallowedGiftsSettings.
const ARCHIVE: u32 = 1 << 0;
const KEEP_UNMUTED: u32 = 1 << 1;
const KEEP_FOLDERS: u32 = 1 << 2;
const HIDE_READ_TIME: u32 = 1 << 3;
const REQUIRE_PREMIUM: u32 = 1 << 4;
const PAID_STARS: u32 = 1 << 5;
const DISALLOWED_GIFTS: u32 = 1 << 6;
const DISPLAY_GIFTS_BUTTON: u32 = 1 << 7;

const NONE: u8 = 0;
const NOT_IN_FOLDERS_UNMUTED: u8 = 1;
const ANY_UNMUTED: u8 = 2;
const SEND_HIDE: u8 = 1 << 5;

// Each pair holds a DisallowedGiftType bit and its TL counterpart.
const GIFT_BITS: [(u8, u32); 5] = [
    (1 << 0, 1 << 1), // Limited
    (1 << 1, 1 << 0), // Unlimited
    (1 << 2, 1 << 2), // Unique
    (1 << 3, 1 << 4), // FromChannels
    (1 << 4, 1 << 3), // Premium
];

#[repr(C)]
pub struct Settings {
    charge_stars: i32,
    unarchive: u8,
    gifts: u8,
    archive: bool,
    hide_read_time: bool,
    require_premium: bool,
}

#[repr(C)]
pub struct WireFlags {
    settings: u32,
    gifts: u32,
}

#[no_mangle]
pub extern "C" fn td_global_privacy_encode(settings: Settings, premium_allowed: bool) -> WireFlags {
    let flags = PAID_STARS
        | DISALLOWED_GIFTS
        | u32::from(settings.archive) * ARCHIVE
        | u32::from(settings.unarchive == NONE) * KEEP_UNMUTED
        | u32::from(settings.unarchive != ANY_UNMUTED) * KEEP_FOLDERS
        | u32::from(settings.hide_read_time) * HIDE_READ_TIME
        | u32::from(settings.require_premium && premium_allowed) * REQUIRE_PREMIUM
        | u32::from(settings.gifts & SEND_HIDE != 0) * DISPLAY_GIFTS_BUTTON;
    let gifts = GIFT_BITS.iter().fold(0, |flags, &(local, wire)| {
        flags | u32::from(settings.gifts & local != 0) * wire
    });
    WireFlags {
        settings: flags,
        gifts,
    }
}

#[no_mangle]
pub extern "C" fn td_global_privacy_decode(flags: u32) -> Settings {
    let unarchive = if flags & KEEP_UNMUTED != 0 {
        NONE
    } else if flags & KEEP_FOLDERS != 0 {
        NOT_IN_FOLDERS_UNMUTED
    } else {
        ANY_UNMUTED
    };
    // C++ reads the optional values at their original notification boundaries.
    Settings {
        charge_stars: 0,
        unarchive,
        gifts: 0,
        archive: flags & ARCHIVE != 0,
        hide_read_time: flags & HIDE_READ_TIME != 0,
        require_premium: flags & REQUIRE_PREMIUM != 0,
    }
}

#[no_mangle]
pub extern "C" fn td_global_privacy_decode_gifts(flags: u32, gift_flags: u32) -> u8 {
    let display = u8::from(flags & DISPLAY_GIFTS_BUTTON != 0) * SEND_HIDE;
    if flags & DISALLOWED_GIFTS == 0 {
        return display;
    }
    GIFT_BITS.iter().fold(display, |gifts, &(local, wire)| {
        gifts | u8::from(gift_flags & wire != 0) * local
    })
}

#[no_mangle]
pub extern "C" fn td_global_privacy_premium_retry(settings: Settings) -> Settings {
    Settings {
        require_premium: false,
        charge_stars: 0,
        gifts: 0,
        ..settings
    }
}

#[no_mangle]
pub extern "C" fn td_global_privacy_paid_peer(kind: u8, id: u64) -> u64 {
    match kind {
        0 | 2 => id, // Self is already a PeerId. User has tag zero.
        3 => id | (1 << 48),
        4 => id | (2 << 48),
        _ => 0, // Anonymous.
    }
}
