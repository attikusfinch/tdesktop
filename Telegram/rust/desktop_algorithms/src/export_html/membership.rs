use super::{append_escaped, Bytes, Write};
use std::ffi::c_void;

#[repr(u8)]
pub enum MembershipAction {
    ChatCreate,
    ChatEditTitle,
    ChatEditPhoto,
    ChatDeletePhoto,
    ChatAddUser,
    ChatDeleteUser,
    ChatJoinedByLink,
    ChannelCreate,
    ChatMigrateTo,
    ChannelMigrateFrom,
}

#[repr(C)]
pub struct MembershipInput {
    action: MembershipAction,
    from: Bytes,
    title: Bytes,
    members: Bytes,
    is_channel: bool,
    has_members: bool,
}

#[no_mangle]
pub unsafe extern "C" fn tg_export_html_membership(
    input: &MembershipInput,
    context: *mut c_void,
    write: Write,
) {
    use MembershipAction::*;

    let (include_from, wording): (bool, &[u8]) = match input.action {
        ChatCreate => (true, b" created group "),
        ChatEditTitle if input.is_channel => (false, b"Channel title changed to "),
        ChatEditTitle => (true, b" changed group title to "),
        ChatEditPhoto if input.is_channel => (false, b"Channel photo changed"),
        ChatEditPhoto => (true, b" changed group photo"),
        ChatDeletePhoto if input.is_channel => (false, b"Channel photo removed"),
        ChatDeletePhoto => (true, b" removed group photo"),
        ChatAddUser => (true, b" invited "),
        ChatDeleteUser => (true, b" removed "),
        ChatJoinedByLink => (true, b" joined group by link from "),
        ChannelCreate => (false, b"Channel "),
        ChatMigrateTo => (true, b" converted this group to a supergroup"),
        ChannelMigrateFrom => (true, b" converted a basic group to this supergroup "),
    };
    let mut text = Vec::new();
    if include_from {
        text.extend_from_slice(unsafe { input.from.read() });
    }
    text.extend_from_slice(wording);

    if matches!(
        input.action,
        ChatCreate | ChatEditTitle | ChannelCreate | ChannelMigrateFrom
    ) {
        text.extend_from_slice(b"&laquo;");
        append_escaped(&mut text, unsafe { input.title.read() });
        text.extend_from_slice(b"&raquo;");
    }
    match input.action {
        ChatCreate if input.has_members => {
            text.extend_from_slice(b" with members ");
            text.extend_from_slice(unsafe { input.members.read() });
        }
        ChatAddUser | ChatDeleteUser | ChatJoinedByLink => {
            text.extend_from_slice(unsafe { input.members.read() });
        }
        ChannelCreate => text.extend_from_slice(b" created"),
        _ => {}
    }
    unsafe { write(context, text.as_ptr(), text.len()) };
}
