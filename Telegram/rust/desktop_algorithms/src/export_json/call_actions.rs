use std::ffi::c_void;

use super::action_fields::{boolean, number, raw, write_fields, ActionField, WriteFields};
use super::{borrow, Bytes};

#[repr(C)]
pub struct PhoneCall {
    duration: i32,
    conference: u8,
    state: u8,
}

#[repr(C)]
pub struct GroupCall {
    duration: i32,
}

#[repr(C)]
pub struct InviteToGroupCall {
    members: Bytes,
}

#[repr(C)]
pub struct GroupCallScheduled {
    date: i64,
}

const MISSED: u8 = 1;
const DISCONNECT: u8 = 2;
const HANGUP: u8 = 3;
const BUSY: u8 = 4;
const MIGRATE_CONFERENCE_CALL: u8 = 5;
const ACTIVE: u8 = 7;

#[no_mangle]
pub unsafe extern "C" fn desktop_export_json_phone_call(
    input: *const PhoneCall,
    write: WriteFields,
    context: *mut c_void,
) {
    let input = unsafe { &*input };
    let conference = input.conference != 0;
    let action: &[u8] = if conference {
        br#""conference_call""#
    } else {
        br#""phone_call""#
    };
    let mut fields: Vec<ActionField<'_>> = Vec::with_capacity(4);
    fields.push((b"action", raw(action)));
    if input.duration != 0 {
        fields.push((b"duration_seconds", number(input.duration)));
    }
    if conference {
        fields.push((b"is_active", boolean(u8::from(input.state == ACTIVE))));
        fields.push((b"is_missed", boolean(u8::from(input.state == MISSED))));
    } else {
        let reason: &[u8] = match input.state {
            BUSY => br#""busy""#,
            DISCONNECT => br#""disconnect""#,
            HANGUP => br#""hangup""#,
            MISSED => br#""missed""#,
            MIGRATE_CONFERENCE_CALL => br#""migrate_conference_all""#,
            _ => b"",
        };
        if !reason.is_empty() {
            fields.push((b"discard_reason", raw(reason)));
        }
    }
    write_fields(&fields, write, context);
}

#[no_mangle]
pub unsafe extern "C" fn desktop_export_json_group_call(
    input: *const GroupCall,
    write: WriteFields,
    context: *mut c_void,
) {
    let input = unsafe { &*input };
    let mut fields: Vec<ActionField<'_>> = Vec::with_capacity(2);
    fields.push((b"action", raw(br#""group_call""#)));
    if input.duration != 0 {
        fields.push((b"duration", number(input.duration)));
    }
    write_fields(&fields, write, context);
}

#[no_mangle]
pub unsafe extern "C" fn desktop_export_json_invite_to_group_call(
    input: *const InviteToGroupCall,
    write: WriteFields,
    context: *mut c_void,
) {
    let input = unsafe { &*input };
    let members = unsafe { borrow(input.members.data, input.members.size) };
    write_fields(
        &[
            (b"action", raw(br#""invite_to_group_call""#)),
            (b"members", raw(members)),
        ],
        write,
        context,
    );
}

#[no_mangle]
pub unsafe extern "C" fn desktop_export_json_group_call_scheduled(
    input: *const GroupCallScheduled,
    write: WriteFields,
    context: *mut c_void,
) {
    let input = unsafe { &*input };
    write_fields(
        &[
            (b"action", raw(br#""group_call_scheduled""#)),
            (b"schedule_date", number(input.date)),
        ],
        write,
        context,
    );
}
