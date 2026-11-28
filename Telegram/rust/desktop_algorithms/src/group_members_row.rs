// State discriminants match MembersRow::State, checked at the C++ boundary.
const ACTIVE: u8 = 0;
const INACTIVE: u8 = 1;
const MUTED: u8 = 2;
const RAISED_HAND: u8 = 3;
const INVITED: u8 = 4;
const CALLING: u8 = 5;
const WITH_ACCESS: u8 = 6;

const IND_ACTIVE: u8 = 1;
const IND_MUTED: u8 = 2;
const IND_RAISED_HAND: u8 = 4;
const IND_INVITED: u8 = 8;
const IND_CALLING: u8 = 16;
const IND_NOT_JOINED: u8 = 32;

#[no_mangle]
pub extern "C" fn tdesktop_group_members_row_audio(
    primary: bool,
    has_primary_audio: bool,
    additional: bool,
    has_additional_audio: bool,
) -> bool {
    (primary && has_primary_audio) || (additional && has_additional_audio)
}

#[no_mangle]
pub extern "C" fn tdesktop_group_members_row_participant(
    muted: bool,
    sounding: bool,
    can_self_unmute: bool,
) -> u8 {
    if !muted || sounding {
        ACTIVE
    } else if can_self_unmute {
        INACTIVE
    } else {
        MUTED
    }
}

#[no_mangle]
pub extern "C" fn tdesktop_group_members_row_blocked(raised_hand: bool) -> u8 {
    if raised_hand {
        RAISED_HAND
    } else {
        MUTED
    }
}

#[no_mangle]
pub extern "C" fn tdesktop_group_members_row_indication(state: u8) -> u8 {
    match state {
        ACTIVE => IND_ACTIVE,
        MUTED => IND_MUTED,
        RAISED_HAND => IND_MUTED | IND_RAISED_HAND,
        INVITED => IND_NOT_JOINED | IND_INVITED,
        CALLING => IND_NOT_JOINED | IND_CALLING,
        WITH_ACCESS => IND_NOT_JOINED,
        _ => 0,
    }
}

#[no_mangle]
pub extern "C" fn tdesktop_group_members_row_speaker(
    speaking: bool,
    muted_by_me: bool,
    state: u8,
) -> bool {
    speaking && !muted_by_me && tdesktop_group_members_row_indication(state) & IND_MUTED == 0
}

#[repr(u8)]
pub enum Status {
    Standard,
    About,
    MutedByMe,
    NotJoined,
}

#[no_mangle]
pub extern "C" fn tdesktop_group_members_row_status(
    state: u8,
    speaking: bool,
    raised_hand_status: bool,
    muted_by_me: bool,
    has_about: bool,
    video: bool,
) -> Status {
    if muted_by_me {
        Status::MutedByMe
    } else if tdesktop_group_members_row_indication(state) & IND_NOT_JOINED != 0 {
        Status::NotJoined
    } else if has_about
        && !video
        && !(if state == RAISED_HAND {
            raised_hand_status
        } else {
            speaking
        })
    {
        Status::About
    } else {
        Status::Standard
    }
}

#[repr(u8)]
pub enum Caption {
    Active,
    RaisedHand,
    Inactive,
}

#[no_mangle]
pub extern "C" fn tdesktop_group_members_row_caption(
    speaking: bool,
    raised_hand_status: bool,
) -> Caption {
    if speaking {
        Caption::Active
    } else if raised_hand_status {
        Caption::RaisedHand
    } else {
        Caption::Inactive
    }
}

#[no_mangle]
pub extern "C" fn tdesktop_group_members_row_action_unavailable(state: u8) -> bool {
    tdesktop_group_members_row_indication(state) & (IND_INVITED | IND_CALLING) != 0
}

#[no_mangle]
pub extern "C" fn tdesktop_group_members_row_status_icon_visible(
    has_icon: bool,
    speaking: bool,
) -> bool {
    has_icon && speaking
}

#[no_mangle]
pub extern "C" fn tdesktop_group_members_row_blob_enter(
    enter: f64,
    now: i64,
    last_time: i64,
    last_sounding: i64,
    kept_for: i64,
    duration: i64,
) -> f64 {
    let finishes_at = last_sounding + kept_for;
    if finishes_at - duration < now {
        ((finishes_at - now) as f64 / duration as f64).clamp(0., 1.)
    } else if enter < 1. {
        (enter + (now - last_time) as f64 / duration as f64).clamp(0., 1.)
    } else {
        enter
    }
}
