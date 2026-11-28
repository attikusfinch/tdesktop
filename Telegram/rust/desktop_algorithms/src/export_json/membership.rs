use std::borrow::Cow;
use std::ffi::c_void;

use super::action_fields::{boolean, number, raw, write_fields, ActionField, WriteFields};
use super::{append_string, borrow, Bytes};

#[repr(C)]
pub struct MembershipAction {
    title: Bytes,
    names: Bytes,
    kind: u8,
}

#[repr(C)]
pub struct MessagePhotoFields {
    path: Bytes,
    size: i64,
    ttl: i64,
    width: i32,
    height: i32,
    spoilered: u8,
    kind: u8,
}

const PHOTO_MEDIA: u8 = 0;
const PHOTO_GROUP_EDIT: u8 = 1;
const PHOTO_SUGGESTION: u8 = 2;

const CREATE_GROUP: u8 = 0;
const EDIT_GROUP_TITLE: u8 = 1;
const INVITE_MEMBERS: u8 = 2;
const REMOVE_MEMBERS: u8 = 3;
const JOIN_GROUP_BY_LINK: u8 = 4;
const CREATE_CHANNEL: u8 = 5;
const MIGRATE_FROM_GROUP: u8 = 6;

fn quoted(value: &[u8]) -> Cow<'static, [u8]> {
    let mut result = Vec::new();
    append_string(&mut result, value);
    Cow::Owned(result)
}

#[no_mangle]
pub unsafe extern "C" fn desktop_export_json_membership_action(
    input: *const MembershipAction,
    write: WriteFields,
    context: *mut c_void,
) {
    let input = unsafe { &*input };
    let action: &[u8] = match input.kind {
        CREATE_GROUP => br#""create_group""#,
        EDIT_GROUP_TITLE => br#""edit_group_title""#,
        INVITE_MEMBERS => br#""invite_members""#,
        REMOVE_MEMBERS => br#""remove_members""#,
        JOIN_GROUP_BY_LINK => br#""join_group_by_link""#,
        CREATE_CHANNEL => br#""create_channel""#,
        MIGRATE_FROM_GROUP => br#""migrate_from_group""#,
        _ => return,
    };

    let mut fields: Vec<ActionField<'_>> = Vec::with_capacity(3);
    fields.push((b"action", raw(action)));
    let title = unsafe { borrow(input.title.data, input.title.size) };
    if !title.is_empty() {
        fields.push((b"title", quoted(title)));
    }
    let names = unsafe { borrow(input.names.data, input.names.size) };
    if !names.is_empty() {
        let key: &[u8] = if input.kind == JOIN_GROUP_BY_LINK {
            b"inviter"
        } else {
            b"members"
        };
        fields.push((key, raw(names)));
    }
    write_fields(&fields, write, context);
}

#[no_mangle]
pub unsafe extern "C" fn desktop_export_json_message_photo_fields(
    input: *const MessagePhotoFields,
    write: WriteFields,
    context: *mut c_void,
) {
    let input = unsafe { &*input };
    let path = unsafe { borrow(input.path.data, input.path.size) };
    let mut fields: Vec<ActionField<'_>> = Vec::with_capacity(6);
    let action: &[u8] = match input.kind {
        PHOTO_MEDIA => b"",
        PHOTO_GROUP_EDIT => br#""edit_group_photo""#,
        PHOTO_SUGGESTION => br#""suggest_profile_photo""#,
        _ => return,
    };
    if !action.is_empty() {
        fields.push((b"action", raw(action)));
    }
    if !path.is_empty() {
        fields.push((b"photo", quoted(path)));
    }
    fields.push((b"photo_file_size", number(input.size)));
    if input.width != 0 && input.height != 0 {
        fields.push((b"width", number(input.width)));
        fields.push((b"height", number(input.height)));
    }
    if input.spoilered != 0 {
        fields.push((b"media_spoiler", boolean(input.spoilered)));
    }
    if input.kind == PHOTO_MEDIA && input.ttl != 0 {
        fields.push((b"self_destruct_period_seconds", number(input.ttl)));
    }
    write_fields(&fields, write, context);
}
