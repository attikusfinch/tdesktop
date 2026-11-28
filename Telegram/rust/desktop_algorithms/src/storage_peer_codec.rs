// This file is part of Telegram Desktop.
// See LEGAL for license and copyright information.

use std::ffi::c_void;

const VERSION_TAG: u64 = 0x77ff_ffff_ffff_ffff;
const VERSION: u64 = 3;
const IMAGE_TAG: u64 = i32::MIN as u32 as u64;

#[repr(i32)]
#[derive(Clone, Copy)]
pub enum Field {
    Id,
    VersionTag,
    Version,
    PhotoId,
    Image,
    PhotoVideo,
    First,
    Last,
    Phone,
    Username,
    Access,
    Flags,
    Placeholder,
    Lastseen,
    Contact,
    BotVersion,
    Guest,
    Name,
    Count,
    Date,
    BodyVersion,
    CreatorLow,
    CreatorHigh,
    OldForbidden,
    Invite,
    Width,
    Height,
    Dc,
    Volume,
    Local,
    Secret,
    Reference,
    ImageTag,
    ImageBytes,
    Status,
    ValidId,
}

#[repr(i32)]
#[derive(Clone, Copy, PartialEq, Eq)]
pub enum Kind {
    Unknown,
    User,
    Chat,
    Channel,
    PeekUserPhone,
}

#[repr(i32)]
pub enum ImageFormat {
    Invalid,
    Legacy,
    Modern,
}

#[repr(C)]
pub struct FlagMapping {
    saved: u64,
    current: u64,
}

type Transfer = unsafe extern "C" fn(*mut c_void, Field, u64) -> u64;

use Field::*;

const USER_NAMES: [Field; 3] = [First, Last, Phone];
const CHAT: [Field; 7] = [
    Name,
    Count,
    Date,
    BodyVersion,
    CreatorLow,
    CreatorHigh,
    Flags,
];
const CHANNEL: [Field; 6] = [Name, Access, Date, BodyVersion, OldForbidden, Flags];

// The ID is validated immediately after both initial words have been read.
#[no_mangle]
pub unsafe extern "C" fn tdesktop_storage_peer_read_header(
    context: *mut c_void,
    transfer: Transfer,
) -> i32 {
    let read = |field| unsafe { transfer(context, field, 0) };
    read(Id);
    let tag = read(VersionTag);
    if read(ValidId) == 0 {
        return 0;
    }
    let version = if tag == VERSION_TAG {
        let version = read(Version) as i32;
        read(PhotoId);
        version
    } else {
        // The adapter retains the second word as the legacy photo ID.
        0
    };
    if read(Image) == 0 {
        return 0;
    }
    if version > 0 {
        read(PhotoVideo);
    }
    1
}

#[no_mangle]
pub unsafe extern "C" fn tdesktop_storage_peer_read_image(
    context: *mut c_void,
    transfer: Transfer,
    app_version: i32,
) -> ImageFormat {
    let read = |field| unsafe { transfer(context, field, 0) };
    if read(Width) != IMAGE_TAG {
        for field in [Height, Dc, Volume, Local, Secret] {
            read(field);
        }
        if app_version >= 1003013 {
            read(Reference);
        }
        if read(Status) != 0 {
            return ImageFormat::Legacy;
        }
    }
    // Even after a failed legacy read, the original reader attempts this read.
    read(ImageBytes);
    if read(Status) != 0 {
        ImageFormat::Modern
    } else {
        ImageFormat::Invalid
    }
}

#[no_mangle]
pub unsafe extern "C" fn tdesktop_storage_peer_read_body(
    context: *mut c_void,
    transfer: Transfer,
    kind: Kind,
    app_version: i32,
    version: i32,
) -> i32 {
    let read = |field| unsafe { transfer(context, field, 0) };
    match kind {
        Kind::Unknown => {}
        Kind::PeekUserPhone => {
            for field in USER_NAMES {
                read(field);
            }
        }
        Kind::User => {
            for field in USER_NAMES {
                read(field);
            }
            read(Username);
            read(Access);
            if app_version >= 9012 {
                read(Flags);
            }
            if app_version >= 9016 {
                read(Placeholder);
            }
            for field in [Lastseen, Contact, BotVersion] {
                read(field);
            }
            if version > 2 {
                read(Guest);
            }
        }
        Kind::Chat | Kind::Channel => {
            let fields: &[Field] = if kind == Kind::Chat { &CHAT } else { &CHANNEL };
            for &field in fields {
                read(field);
            }
            read(Invite);
        }
    }
    (version > 1) as i32
}

#[no_mangle]
pub unsafe extern "C" fn tdesktop_storage_peer_write_image(
    context: *mut c_void,
    transfer: Transfer,
) {
    unsafe {
        transfer(context, ImageTag, IMAGE_TAG);
        transfer(context, ImageBytes, 0);
    }
}

#[no_mangle]
pub extern "C" fn tdesktop_storage_peer_image_size(payload_size: u32) -> u32 {
    payload_size.wrapping_add(8)
}

#[no_mangle]
pub unsafe extern "C" fn tdesktop_storage_peer_write_or_size(
    context: *mut c_void,
    transfer: Transfer,
    kind: Kind,
    creator: u64,
    sizing: i32,
) -> u32 {
    let mut size = 0u32;
    let mut field = |field, value| {
        let width = if sizing == 0 {
            unsafe { transfer(context, field, value) };
            0
        } else {
            match field {
                Image | First | Last | Phone | Username | Placeholder | Name | Invite => unsafe {
                    transfer(context, field, 0) as u32
                },
                Id | VersionTag | PhotoId | Access => 8,
                _ => 4,
            }
        };
        size = size.wrapping_add(width);
    };
    for (name, value) in [
        (Id, 0),
        (VersionTag, VERSION_TAG),
        (Version, VERSION),
        (PhotoId, 0),
        (Image, 0),
        (PhotoVideo, 0),
    ] {
        field(name, value);
    }
    match kind {
        Kind::Unknown | Kind::PeekUserPhone => {}
        Kind::User => {
            for name in USER_NAMES {
                field(name, 0);
            }
            for name in [
                Username,
                Access,
                Flags,
                Placeholder,
                Lastseen,
                Contact,
                BotVersion,
                Guest,
            ] {
                field(name, 0);
            }
        }
        Kind::Chat => {
            for name in CHAT {
                let value = match name {
                    CreatorLow => creator as u32,
                    CreatorHigh => ((creator >> 32) as u32) << 8,
                    _ => 0,
                };
                field(name, u64::from(value));
            }
            field(Invite, 0);
        }
        Kind::Channel => {
            for name in CHANNEL {
                field(name, 0);
            }
            field(Invite, 0);
        }
    }
    size
}

#[no_mangle]
pub extern "C" fn tdesktop_storage_peer_creator(low: u32, high: u32) -> u64 {
    u64::from(low) | (u64::from(high >> 8) << 32)
}

#[no_mangle]
pub unsafe extern "C" fn tdesktop_storage_peer_flags(
    kind: Kind,
    app_version: i32,
    saved: u32,
    current: u64,
    legacy_field: i32,
    left: u64,
    forbidden: u64,
    mapping: *const FlagMapping,
    count: u32,
) -> u64 {
    if app_version >= 2008007 {
        return u64::from(saved);
    }
    let mut mask = 0;
    let mut set = 0;
    if kind == Kind::Chat && app_version < 9012 {
        if saved == 1 {
            set |= left;
        }
    } else {
        for entry in unsafe { std::slice::from_raw_parts(mapping, count as usize) } {
            mask |= entry.current;
            if u64::from(saved) & entry.saved != 0 {
                set |= entry.current;
            }
        }
    }
    let old_forbidden = match kind {
        Kind::Chat => legacy_field as u32 & 0xff == 1,
        Kind::Channel => legacy_field != 0,
        _ => false,
    };
    if old_forbidden {
        set |= forbidden;
    }
    (current & !mask) | set
}
